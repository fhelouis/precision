# FCP PRECISION · icona 1024 PNG senza Electron: una pagina disegna precision-icon.svg su un canvas e la rimanda qui.
# uso (dalla cartella FCP PLUGINS): python3 -I PRECISION/app/scripts/icon-server.py  -> http://127.0.0.1:8766
import http.server, os, base64
APP = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BRAND = os.path.join(os.path.dirname(os.path.dirname(APP)), 'VIXER', 'brand', 'precision')
PAGE = b'''<!doctype html><meta charset=utf-8><body style="background:#888"><canvas id=c width=1024 height=1024></canvas><script>
async function make(){const svg=await (await fetch('/icon.svg')).text();const img=new Image();
img.src='data:image/svg+xml;base64,'+btoa(unescape(encodeURIComponent(svg)));await img.decode();
const g=document.getElementById('c').getContext('2d');g.clearRect(0,0,1024,1024);g.drawImage(img,0,0,1024,1024);
const r=await fetch('/save',{method:'POST',body:document.getElementById('c').toDataURL('image/png')});return await r.text();}
</script>'''
class H(http.server.BaseHTTPRequestHandler):
    def _send(self, body, ct):
        self.send_response(200); self.send_header('Content-Type', ct); self.send_header('Content-Length', str(len(body))); self.end_headers(); self.wfile.write(body)
    def do_GET(self):
        if self.path == '/icon.svg': self._send(open(os.path.join(BRAND, 'precision-icon.svg'), 'rb').read(), 'image/svg+xml')
        else: self._send(PAGE, 'text/html; charset=utf-8')
    def do_POST(self):
        data = self.rfile.read(int(self.headers['Content-Length'])).decode()
        png = base64.b64decode(data.split(',', 1)[1])
        os.makedirs(os.path.join(APP, 'build'), exist_ok=True)
        for p in (os.path.join(APP, 'build', 'icon.png'), os.path.join(BRAND, 'precision-icon-1024.png')): open(p, 'wb').write(png)
        self._send(f'salvata: {len(png)} byte'.encode(), 'text/plain; charset=utf-8')
http.server.HTTPServer(('127.0.0.1', 8766), H).serve_forever()
