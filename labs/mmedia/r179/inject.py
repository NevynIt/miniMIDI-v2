from pathlib import Path
src=Path('rp/replay.cpp').read_text()
src=src[:src.index('bool read(void')] + '''
Player &fresh() {
 if(current)current->~Player();
 memset(workspace,0,sizeof workspace);
 current=new(workspace)Player({nullptr,observe,nullptr,medium.store()});
 return *current;
}
''' +src[src.index('bool signal('):]
src=src.replace(', pages[2][100][2048]','').replace('p.open(mm161::Source::bytes(image, bytes))','p.open(medium.current())')
src=src.replace('used = p.save(mm161::Sink::bytes(saved, cap), 3);','''used=p.save(medium.begin(),3);
 TEST(medium.commit(used));
 restart();
 TEST(medium.current().read(0,saved,used));''')
src=src.replace('q.open(mm161::Source::bytes(saved, used))','q.open(medium.current())')
src=src[:src.index('int main(int argc')]+'''#endif
#include "test.inc"
'''
Path('suite.cpp').write_text('#include "driver.hpp"\n'+src)
