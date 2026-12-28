from http.server import SimpleHTTPRequestHandler,ThreadingHTTPServer
import subprocess,threading,os
from pathlib import Path
os.chdir(Path(__file__).parent)
class Quiet(SimpleHTTPRequestHandler):
 def log_message(self,*args):pass
with ThreadingHTTPServer(('127.0.0.1',0),Quiet) as s:
 threading.Thread(target=s.serve_forever,daemon=True).start()
 try:subprocess.run(['node','browser.cjs',f'http://127.0.0.1:{s.server_port}/'],check=True)
 finally:s.shutdown()
