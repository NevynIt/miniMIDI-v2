"""Route the pinned reference's boundary calls through the board adapter.
Keep the action list, player sources, assertions and external media unchanged."""
from pathlib import Path
src=Path('inputs/common/reference/replay.cpp').read_text()
def replace(a,b):
 global src
 assert src.count(a)==1,a
 src=src.replace(a,b)
replace('#include "player.hpp"','#include "sim.hpp"')
replace('  auto send =','  crossing::Rig rig(p); sim::Session liveIO(rig);\n  auto send =')
replace('p.receive(ticket[role - 101], st, a, b) == Code::Ok','liveIO.input(role,st,a,b)')
replace('p.render(pcm + 2 * p.frame(), n)','liveIO.render(pcm + 2 * p.frame(), n)')
replace('      for (unsigned id = 101;', '      liveIO.attach();\n      for (unsigned id = 101;')
replace('p.attach(id, ticket[id - 101]) == Code::Ok','(ticket[id-101]=rig.roles[id-101]).generation')
replace('p.detach(old) == Code::Ok','liveIO.loss()')
replace('p.attach(Keys, ticket[0]) == Code::Ok','liveIO.retry() && (ticket[0]=rig.roles[0]).generation')
replace('      p.panic();','      rig.panic();')
replace('&& p.resume());','&& rig.resume());')
replace('    case Paint: {','    case Paint: {\n      TEST(rig.paint(0)&&rig.paint(1));')
replace('      used = p.save','      liveIO.summary();\n      used = p.save')
Path('build/cross.cpp').write_text(src)
