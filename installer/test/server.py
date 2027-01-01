"""Serves a folder for the installer test. Breaks the first answer for part 2 halfway, and can go slowly.
   server.py <folder> <port> <bytes per second, 0 for full speed>"""
import http.server, os, sys, time
folder, port, rate = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]); broken = set()
class H(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        name = os.path.join(folder, os.path.basename(self.path))
        if not os.path.isfile(name): return self.send_error(404)
        data = open(name, 'rb').read(); cut = name.endswith('.002') and name not in broken; broken.add(name)
        self.send_response(200); self.send_header('Content-Length', str(len(data))); self.end_headers()
        end = len(data) // 2 if cut else len(data); step = max(rate // 10, 1) if rate else 1 << 20
        try:
            for i in range(0, end, step):
                self.wfile.write(data[i:min(i + step, end)])
                if rate: time.sleep(.1)
        except OSError: pass
        if cut: print('cut', self.path, flush=True); self.close_connection = True
http.server.ThreadingHTTPServer(('127.0.0.1', port), H).serve_forever()
