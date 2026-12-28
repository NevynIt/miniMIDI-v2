"""Run from this directory with Emscripten active. Only temporary builds."""
from pathlib import Path
from subprocess import run, PIPE
from tempfile import TemporaryDirectory

def call(*args, reject=None):
    result = run(args, stdout=PIPE, stderr=PIPE, text=True)
    if reject:
        assert result.returncode and reject in result.stderr, result.stderr
    elif result.returncode:
        raise RuntimeError(f"{args}: {result.stderr}")
    return result.stdout.strip()

if not __debug__:
    raise SystemExit("Run Python without -O so checks are active")

flags = ['-std=c++17', '-Os', '-ffp-contract=off', '-fno-fast-math',
         '-Wall', '-Wextra', '-Werror']
targets = {
    'm0': ['-mcpu=cortex-m0plus', '-mthumb', '-mfloat-abi=soft'],
    'm33': ['-mcpu=cortex-m33', '-mthumb', '-mfloat-abi=hard', '-mfpu=fpv5-sp-d16'],
}

def sizes(tool, path):
    return int(call(tool, path).splitlines()[1].split()[0])

def wasm_code(path):
    stream = iter(path.read_bytes()[8:])
    def number():
        n = shift = 0
        while True:
            b = next(stream)
            n |= (b & 127) << shift
            if b < 128:
                return n
            shift += 7
    for section in stream:
        length = number()
        if section == 10:
            return length
        for _ in range(length):
            next(stream)
    raise ValueError('missing WASM code')

with TemporaryDirectory(dir='.') as tmp:
    root = Path(tmp).resolve()
    for compiler in ['g++','clang++','arm-none-eabi-g++','em++','node']:
        print(call(compiler, '--version').splitlines()[0])
    for fmt in ['Q15','F32']:
        for policy in ['FINAL','EACH']:
            name = f'{fmt}_{policy}'.lower()
            symbol = 'mix_' + name
            f = flags + ['-D'+fmt, '-D'+policy]
            obj, exe = root/'mix.o', root/'test'
            call('g++', *f, '-c', 'mix.cpp', '-o', obj)
            call('g++', *f, obj, 'check.cpp', '-o', exe)
            results = call(exe)
            expected = Path('expected.txt').read_text().splitlines()
            row = next(line.split()[1:] for line in expected if line.startswith(name+' '))
            assert results.split() == row, (name, results)
            call('clang++', *f, '-fsanitize=undefined', '-fsanitize-undefined-trap-on-error',
                 'mix.cpp','check.cpp','-o',exe)
            assert call(exe) == results
            call('em++', *f, 'mix.cpp','check.cpp','-sENVIRONMENT=node',
                 '-sWASM_ASYNC_COMPILATION=0','-o',root/'test.js')
            assert call('node',root/'test.js') == results
            wasm = root/'mix.wasm'
            call('em++', *f, 'mix.cpp','--no-entry','-sSTANDALONE_WASM',
                 '-sEXPORTED_FUNCTIONS=_'+symbol,'-o',wasm)
            print(name, 'host text', sizes('size',obj), 'wasm code/file',
                  wasm_code(wasm), wasm.stat().st_size)
            for target, cpu in targets.items():
                arm, elf = root/'arm.o', root/'arm.elf'
                call('arm-none-eabi-g++', *cpu, *f, '-c','mix.cpp','-o',arm)
                helpers = call('arm-none-eabi-nm','-u',arm).split()
                call('arm-none-eabi-g++', *cpu, '-nostdlib','-Wl,-e,'+symbol,
                     arm,'-lgcc','-o',elf)
                print(target, 'object/linked text', sizes('arm-none-eabi-size',arm),
                      sizes('arm-none-eabi-size',elf), *helpers)
    # The last object is F32/EACH. Callers must agree on both choices.
    for fmt, policy in [('Q15','EACH'), ('F32','FINAL')]:
        call('g++', *flags, '-D'+fmt, '-D'+policy, 'check.cpp',obj,'-o',exe,
             reject='mix_'+fmt.lower()+'_'+policy.lower())
    for bad in [[], ['-DF32','-DQ15','-DEACH'], ['-DQ15'], ['-DF32','-DEACH','-DFINAL']]:
        call('g++', *flags, *bad, '-fsyntax-only','mix.cpp',reject='Choose one')
    print('Numerical, configuration and mixed-object checks passed')
