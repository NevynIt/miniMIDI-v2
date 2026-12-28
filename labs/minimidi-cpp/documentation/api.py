"""Generate the offline reference index from the maintained C++17 headers."""
import argparse
from collections import Counter, defaultdict
from hashlib import sha256
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile
import xml.etree.ElementTree as ET

from clang import cindex

ROOT = Path(__file__).resolve().parents[1]
CONFIG = """
INPUT = include/minimidi
RECURSIVE = YES
FILE_PATTERNS = *.hpp
INCLUDE_PATH = include
STRIP_FROM_PATH = include/
EXTRACT_ALL = YES
EXTRACT_PRIVATE = YES
EXTRACT_STATIC = YES
EXTRACT_PRIV_VIRTUAL = YES
GENERATE_XML = YES
XML_PROGRAMLISTING = NO
GENERATE_HTML = NO
GENERATE_LATEX = NO
QUIET = YES
HAVE_DOT = NO
"""


def prose(node, path):
    return ' '.join(' '.join(x.itertext()).strip() for x in node.findall(path)).strip()


def explanation(node):
    # A compound owns only its direct descriptions. Its XML subtree also
    # contains every member's descriptions, even private ones.
    result = dict(ref=node.get('id'), parameters={}, templates={}, returns='')
    for tag, field in [('briefdescription', 'brief'), ('detaileddescription', 'detail')]:
        for parent in node.findall(f'{tag}//para'):
            for child in list(parent):
                if child.tag == 'parameterlist':
                    key = {'param': 'parameters', 'templateparam': 'templates'}.get(child.get('kind'))
                    if not key:
                        continue
                    for item in child.findall('parameteritem'):
                        for name in item.findall('parameternamelist/parametername'):
                            result[key][prose(name, '.').rstrip('.')] = prose(item, 'parameterdescription')
                elif child.tag == 'simplesect' and child.get('kind') == 'return':
                    result['returns'] = (result['returns'] + ' ' + prose(child, '.')).strip()
                else:
                    continue
                parent.remove(child)
        result[field] = prose(node, tag)
    return result


def unqualified(name):
    if name.startswith('operator'):
        return name
    # Strip template arguments before splitting scopes, including nested
    # arguments that themselves contain ::, but keep the nested type suffix.
    while re.search(r'<[^<>]*>', name):
        name = re.sub(r'<[^<>]*>', '', name)
    return name.split('::')[-1]


def compact(text):
    return ''.join(text.split())


def xml_index(directory):
    subprocess.run(['doxygen', '-'], cwd=ROOT, check=True, text=True,
                   input=CONFIG + f'OUTPUT_DIRECTORY = "{directory}"\n')
    index = defaultdict(dict)
    for path in sorted((directory / 'xml').glob('*.xml')):
        compound = ET.parse(path).find('compounddef')
        if compound is None:
            continue
        for node in [compound, *compound.findall('.//memberdef')]:
            loc = node.find('location')
            if loc is None or node.get('kind') in ('file', 'dir'):
                continue
            name = node.findtext('name') or node.findtext('compoundname')
            name = unqualified(name)
            key = (loc.get('file'), int(loc.get('line')), name)
            index[key][node.get('id')] = (node, explanation(node))
            for value in node.findall('enumvalue'):
                index[key + (value.findtext('name'),)][value.get('id')] = (value, explanation(value))
    if not index:
        raise ValueError('Empty Doxygen inventory')
    return index


def digest(value):
    return sha256(value.encode()).hexdigest()[:20]


FUNCTIONS = {'FUNCTION_DECL', 'FUNCTION_TEMPLATE', 'CXX_METHOD', 'CONVERSION_FUNCTION'}


def is_deleted(cursor):
    # libclang 14 lacks is_deleted_method. Ignore comments between the tokens.
    tokens = [t.spelling for t in cursor.get_tokens() if t.kind != cindex.TokenKind.COMMENT]
    return tokens[-2:] == ['=', 'delete']


def inventory(files):
    unit = cindex.Index.create().parse('all.cpp', args=['-std=c++17', '-Iinclude'],
        options=cindex.TranslationUnit.PARSE_DETAILED_PROCESSING_RECORD,
        unsaved_files=[('all.cpp', ''.join(f'#include <{h}>\n' for h in files))])
    for diagnostic in unit.diagnostics:
        if diagnostic.severity >= cindex.Diagnostic.Error:
            raise ValueError(str(diagnostic))
    edges = defaultdict(list)
    rows = {}
    references = defaultdict(set)
    ids = {}

    def visit(cursor, parent=None):
        kind = cursor.kind.name
        header = cursor.location.file.name.removeprefix('include/')
        children = list(cursor.get_children())
        if kind == 'UNEXPOSED_DECL' and not cursor.spelling:
            for child in children:
                visit(child, parent)
            return
        start, end = cursor.extent.start.offset, cursor.extent.end.offset
        params, templates = [], []
        for child in children:
            tag = child.kind.name
            if tag == 'COMPOUND_STMT':
                end = child.extent.start.offset
            elif tag == 'PARM_DECL' or tag.startswith('TEMPLATE_') and tag.endswith('_PARAMETER'):
                items = params if tag == 'PARM_DECL' else templates
                items.append(dict(name=child.spelling, signature=files[header][
                    child.extent.start.offset:child.extent.end.offset].decode()))
        prefix = files[header][:start].rsplit(b'\n', 1)[-1]
        if prefix.strip() == b'[[nodiscard]]':
            start -= len(prefix.lstrip())
        signature = files[header][start:end].decode().strip()
        signature = re.sub(r'(?m)^ *///.*\n', '', signature)
        if kind == 'UNEXPOSED_DECL' and signature.startswith('template'):
            for part in signature.split('<', 1)[1].split('>', 1)[0].split(','):
                templates.append(dict(name=part.split()[-1], signature=part.strip()))
        if kind in ('STRUCT_DECL', 'CLASS_DECL', 'CLASS_TEMPLATE', 'ENUM_DECL',
                    'CLASS_TEMPLATE_PARTIAL_SPECIALIZATION', 'UNION_DECL', 'NAMESPACE'):
            signature = signature.partition('{')[0].strip()
        name = cursor.spelling.split('<')[0] if kind in ('CONSTRUCTOR', 'DESTRUCTOR') or (kind == 'FUNCTION_TEMPLATE' and '<' in cursor.spelling and not cursor.spelling.startswith('operator')) else cursor.spelling
        if kind == 'CLASS_TEMPLATE_PARTIAL_SPECIALIZATION':
            name = cursor.displayname
        name = name or kind.lower()
        scope = parent
        if scope and scope['kind'] == 'FRIEND_DECL':
            while scope and scope['kind'] != 'NAMESPACE':
                scope = rows.get(scope['parent'])
        qualified = (scope['qualified'] + '::' if scope else '') + name
        if kind == 'NAMESPACE':
            signature = 'namespace ' + qualified
        usr = cursor.get_usr()
        identity = usr if usr and usr != 'c:' else qualified + signature
        key = qualified + '#' + digest(identity)
        if usr and usr != 'c:':
            ids[usr] = key
        location = dict(header=header, line=cursor.location.line, column=cursor.location.column)
        previous = rows.get(key)
        if previous and (kind == 'NAMESPACE' or not cursor.is_definition()):
            row = previous
            row['locations'].append(location)
        else:
            if previous and previous['parent']:
                rows[previous['parent']]['members'].remove(key)
            deleted = 'delete' in signature and is_deleted(cursor)
            result = '' if deleted else cursor.result_type.spelling
            row = rows[key] = dict(id=key, qualified=qualified, name=name, kind=kind,
                parent=scope['id'] if scope else None, members=[],
                locations=[location] + (previous['locations'] if previous else []),
                access=cursor.access_specifier.name, signature=signature, type=cursor.type.spelling,
                deleted=deleted, hasResult=kind in FUNCTIONS and result not in ('', 'void'),
                returns=result, parameters=params, templates=templates)
            if scope:
                scope['members'].append(key)
        if parent and parent is not scope:
            references[parent['id']].add(usr)
        for child in children:
            if child.kind.name == 'CXX_ACCESS_SPEC_DECL':
                continue
            if child.kind.is_declaration() and child.kind.name != 'PARM_DECL' and not child.kind.name.startswith('TEMPLATE_'):
                visit(child, row)
            else:
                for sub in child.walk_preorder():
                    if sub.kind.name == 'STATIC_ASSERT':
                        visit(sub, row)
                    if sub.kind.is_reference() and sub.referenced:
                        references[key].add(sub.referenced.get_usr())

    for cursor in unit.cursor.get_children():
        if cursor.location.file and cursor.location.file.name.removeprefix('include/') in files:
            if cursor.kind.name == 'INCLUSION_DIRECTIVE':
                target = cursor.get_included_file().name.removeprefix('include/')
                if target in files:
                    edges[cursor.location.file.name[8:]].append(target)
            elif cursor.kind.is_declaration():
                visit(cursor)
    for key, row in rows.items():
        row['dependencies'] = sorted({ids[u] for u in references[key] if u in ids} - {key})
    return rows, edges


def owned_docs(rows, xml):
    # Group both sides first. A single XML record can still collide with
    # multiple AST records when Doxygen missed an overload.
    candidates = defaultdict(dict)
    for row in rows.values():
        enum = row['kind'] == 'ENUM_CONSTANT_DECL'
        owner = rows[row['parent']] if enum else row
        for loc in owner['locations']:
            key = (loc['header'], loc['line'], unqualified(owner['name']))
            if enum:
                key += (row['name'],)
            candidates[key][row['id']] = row
    docs = defaultdict(dict)
    for key, group in candidates.items():
        records = xml.get(key, {})
        for ref, (node, doc) in records.items():
            matches = list(group.values())
            if node.get('kind') == 'friend':
                matches = [r for r in matches if r['kind'] in FUNCTIONS or r['kind'] == 'FRIEND_DECL']
            if len(matches) > 1 or len(records) > 1:
                qualified = node.findtext('qualifiedname') or node.findtext('compoundname') or ''
                matches = [r for r in matches if compact(r['qualified']) == compact(qualified)]
                args = compact(node.findtext('argsstring') or '')
                if args:
                    matches = [r for r in matches if compact(r['signature']).endswith(args)]
            if len(matches) != 1:
                continue
            row = matches[0]
            target = docs[row['id']]
            if target.keys() & records.keys():
                raise ValueError(f"Ambiguous Doxygen ownership for {row['qualified']} at {key}")
            scoped = doc.copy()
            for field in ('templates','parameters'):
                names = {p['name'] for p in row[field]}
                scoped[field] = {k: v for k, v in doc[field].items() if k in names}
            if not row['hasResult']:
                scoped['returns'] = ''
            target[ref] = scoped
    return docs


def assemble():
    files = {str(p.relative_to('include')): p.read_bytes()
             for p in sorted(Path('include/minimidi').rglob('*.hpp'))}
    rows, edges = inventory(files)
    pins = json.loads(Path('provenance.json').read_text())
    headers = {h: dict(includes=sorted(set(edges[h])), declarations=[],
                       sha256=sha256(data).hexdigest(),
                       origin=next((k for k,v in pins.items() if v['header']==Path(h).name), None))
               for h,data in files.items()}
    with tempfile.TemporaryDirectory() as tmp:
        xml = xml_index(Path(tmp))
    by_owner = owned_docs(rows, xml)
    used = set()
    counts = Counter()
    for row in rows.values():
        for loc in row['locations']:
            headers[loc['header']]['declarations'].append(row['id'])
        docs = by_owner[row['id']]
        row['documentation'] = list(docs.values())
        used.update(docs)
        missing = []
        if not docs:
            missing.append('xml')
        # Doxygen omits static assertions. Preserve the XML discrepancy
        # independently while requiring adjacent source prose for coverage.
        if not docs and row['kind'] == 'STATIC_ASSERT':
            loc = row['locations'][0]
            lines = files[loc['header']].decode().splitlines()
            before = lines[loc['line']-2].strip() if loc['line'] > 1 else ''
            if before.startswith('///') and before[3:].strip():
                docs['source'] = dict(ref=None, brief=before[3:].strip(), detail='',
                                      parameters={}, templates={}, returns='')
                row['documentation'] = list(docs.values())
                missing.remove('xml')
        if not any(d['brief'] or d['detail'] for d in docs.values()):
            missing.append('prose')
        for field in ('templates','parameters'):
            for i, item in enumerate(row[field]):
                if (field == 'parameters' and not item['name'] and len(row[field]) == 1
                        and row['deleted'] and any(
                            'unnamed parameter' in (d['brief'] + d['detail']) for d in docs.values())):
                    continue
                if not any(d[field].get(item['name']) for d in docs.values()):
                    missing.append(f"{field}/{i}")
        if row['hasResult'] and not any(d['returns'] for d in docs.values()):
            missing.append('returns')
        row['missing'] = missing
        counts.update(x.split('/')[0] for x in missing)
    unmatched = sorted({ref for group in xml.values() for ref in group} - used)
    revision = subprocess.check_output(['git', 'rev-parse', 'HEAD'], text=True).strip()
    clang_only = [k for k,r in rows.items() if not any(d['ref'] for d in r['documentation'])]
    return dict(schema=1, revision=revision, headers=headers, declarations=rows, provenance=pins,
                coverage=dict(clangOnly=clang_only, missing=counts, unmatchedXml=unmatched, total=len(rows)))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output', type=Path)
    parser.add_argument('--enforce', action='append', default=[], metavar='HEADER')
    args = parser.parse_args()
    output = args.output.resolve()
    os.chdir(ROOT)
    if os.getenv('LIBCLANG_FILE'):
        cindex.Config.set_library_file(os.environ['LIBCLANG_FILE'])
    model = assemble()
    output.write_text(json.dumps(model, indent=2, ensure_ascii=False) + '\n')
    report = model['coverage']
    print(report['total'], dict(report['missing']), len(report['unmatchedXml']), 'unmatched XML')
    for header in args.enforce:
        keys = model['headers'][header]['declarations']
        if not keys or any(model['declarations'][k]['missing'] for k in keys):
            raise SystemExit(f'Incomplete coverage in {header}')
