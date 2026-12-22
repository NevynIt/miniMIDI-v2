"""Build a self-contained small profile from the tested sequencer sources."""
from pathlib import Path
import hashlib
import shutil
import subprocess
import sys

lab = Path(__file__).resolve().parent.parent
out = lab / "build/r160"
out.mkdir(exist_ok=True, parents=True)
rack = Path(sys.argv[1]) if len(sys.argv)>1 else Path("/mnt/data/miniMIDI-parity/R159")
assert hashlib.sha256((rack/"SHA256SUMS").read_bytes()).hexdigest()=="61ccbb165c6c7e0d748b15ee78f06d7b9a0bbd2579b4b4d380f6665fe60dce49"
subprocess.run(["sha256sum","-c","--quiet","SHA256SUMS"],cwd=rack,check=True)
shutil.copytree(rack/"runtime",out/"rack",dirs_exist_ok=True)
shutil.copy(rack/"REVISION",out/"rack/REVISION")
rt=out/"runtime"
for file in ("editor.cpp","player.cpp","record.cpp","transport.cpp","internal.hpp"):
    (rt/"src").mkdir(parents=True,exist_ok=True)
    shutil.copy(lab/"src"/file,rt/"src")
for file in ("sequencer.hpp","detail/state.hpp","cues.hpp"):
    (rt/"mini"/file).parent.mkdir(exist_ok=True,parents=True)
    shutil.copy(lab/"include/mini"/file,rt/"mini"/file)
for file in ("mm160.hpp","tape.hpp","CMakeLists.txt"):
    shutil.copy(lab/"r160"/file,rt)
shutil.copy(lab/"studio/project.hpp",rt/"score.hpp")
shutil.copy(lab.parents[1]/"LICENSE",rt)
# Keep all 8 x 8 patterns and the SQP1 layout. Apply identical bounds
# to every translation unit, including a consumer built outside CMake.
header=rt/"mini/sequencer.hpp"
text=header.read_text()
for field,old,new in [('maxRows',1536,128),('maxPasses',128,16),('historySize',768,64),
                      ('queueSize',256,32),('maxVoices',128,32),('maxRequests',48,12)]:
    assert text.count(f"{field} = {old}")==1
    text=text.replace(f"{field} = {old}",f"{field} = {new}")
header.write_text(text)
for file in ("example.cpp","files.cpp","check.cpp","smoke.sh","verify.py","wasm.cjs","bare.ld","arm.py"):
    shutil.copy(lab/"r160"/file,out)

# R157 test-only consumer. The runtime has no UI dependency.
pin="1cb16dff6f657c0baf29f5afb62c7a39b96ff009"
for file in ("GRIDPICO-LICENSE","r157/apc.hpp","performance/controls.hpp","performance/song.hpp",
             "performance/kit.hpp","r66/files.hpp","r135/keys.hpp"):
    path=out/"apc"/file
    path.parent.mkdir(exist_ok=True,parents=True)
    path.write_bytes(subprocess.check_output(["git","show",pin+":labs/apc-emulator/"+file]))
shutil.copy(lab.parents[1]/"LICENSE",out/"apc")
shutil.copy(lab/"r160/follow.cpp",out)
shutil.copy(lab/"r160/follow.hpp",rt)
shutil.copy(lab/"r160/standalone.cmake",out/"CMakeLists.txt")
