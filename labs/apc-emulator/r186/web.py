"""Fixed musical gestures only. No path, session or command forwarding."""
import http.server, socket, socketserver, time
from pathlib import Path

ADDRESS='10.42.0.1'
PAGE=Path(__file__).with_name('play.html').read_bytes()
BUTTONS={str(i):f'note 1 {i} 90' for i in range(60,73)}
BUTTONS.update({k:k for k in ('enable','mute','play','stop','panic')})

def request(line):
    with socket.socket(socket.AF_UNIX,socket.SOCK_SEQPACKET) as s:
        s.settimeout(2)
        s.connect('/run/minimidi-crossing15/control')
        s.sendall(line.encode())
        return s.recv(160)==b'ok'

class Player(http.server.BaseHTTPRequestHandler):
    def setup(self):
        super().setup()
        self.connection.settimeout(2)
    def log_message(self,*args): pass
    def reply(self,status,data=b'',mime='text/html; charset=utf-8'):
        self.send_response(status)
        self.send_header('Content-Type',mime)
        self.send_header('Content-Length',str(len(data)))
        self.send_header('X-Frame-Options','DENY')
        self.end_headers()
        self.wfile.write(data)
    def do_GET(self):
        for n in range(60,73):
            if self.path=='/'+str(n)+'.wav':
                return self.reply(200,Path(__file__).with_name(str(n)+'.wav').read_bytes(),'audio/wav')
        self.reply(200,PAGE) if self.path=='/' else self.reply(404)
    def do_POST(self):
        key=self.path[1:]
        if self.headers.get('X-Music')!='1' or key not in BUTTONS:
            return self.reply(403)
        try:
            if key.isdigit():
                try:
                    ok=request(BUTTONS[key])
                    time.sleep(.19)
                finally:
                    request('note 1 '+key+' 0')
            else:
                ok=request(BUTTONS[key])
            self.reply(200 if ok else 409)
        except OSError:
            self.reply(503)

class Server(http.server.HTTPServer):
    def server_bind(self):
        # Skip reverse DNS on the isolated link.
        socketserver.TCPServer.server_bind(self)

if __name__=='__main__':
    with Server((ADDRESS,8080),Player) as server:
        server.serve_forever()
