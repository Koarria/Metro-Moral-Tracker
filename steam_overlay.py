"""Standalone browser overlay for desktop browsers, Steam and OBS. No game injection or external network."""
from __future__ import annotations

import json
from pathlib import Path
import queue
import re
import struct
import sys
import threading
import time
import tkinter as tk
from tkinter import ttk, messagebox, colorchooser
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import urlencode

# Reuse the exact same verified game reader and calculations as the desktop EXE.
from live_tracker import SampleWorker, summarize, threshold_text, ENDING_THRESHOLD
from chapters import CHAPTERS, chapter_rows, forecast
from moral_tasks import CHAPTER_NOTES, chapter_tasks, chapter_task_summary
from spoiler_panel import format_task

HOST = '127.0.0.1'
PORT = 8765
MAX_SAMPLE_AGE = 4.0
ROOT = Path(__file__).resolve().parent
RESOURCES = {
    '/': ('overlay.html', 'text/html; charset=utf-8'),
    '/overlay.css': ('overlay.css', 'text/css; charset=utf-8'),
    '/overlay.js': ('overlay.js', 'application/javascript; charset=utf-8'),
    '/webcam': ('webcam.html', 'text/html; charset=utf-8'),
    '/webcam.css': ('webcam.css', 'text/css; charset=utf-8'),
    '/webcam.js': ('webcam.js', 'application/javascript; charset=utf-8'),
}



# URL settings belong to each OBS scene/source, not a global config file.
WEBCAM_DEFAULT_COLOR = '#ffffff'
WEBCAM_DEFAULT_SIZE = 52
WEBCAM_MAX_TEXT = 64


def clean_webcam_text(value):
    # Keep one line of literal Unicode text, bounded independently of the URL.
    text = re.sub(r"[\x00-\x20\x7f-\x9f\u00a0\u1680\u2000-\u200a\u2028\u2029\u202f\u205f\u3000\ufeff]+", " ", value or "")
    return text.strip(" ")[:WEBCAM_MAX_TEXT].rstrip(" ")


def webcam_url(base, color=WEBCAM_DEFAULT_COLOR, size=WEBCAM_DEFAULT_SIZE,
               label=False, outline=True, suffix="", prefix=None):
    color = str(color).removeprefix('#').lower()
    if not re.fullmatch(r'[0-9a-f]{6}', color):
        color = WEBCAM_DEFAULT_COLOR[1:]
    raw_size = str(size)
    size = int(raw_size) if re.fullmatch(r'[0-9]{1,3}', raw_size) else WEBCAM_DEFAULT_SIZE
    if not 16 <= size <= 160:
        size = WEBCAM_DEFAULT_SIZE
    settings = {'color': color, 'size': size, 'label': int(bool(label)),
                'outline': int(bool(outline))}
    # Legacy label=1 URLs still work; an explicit prefix (even empty) takes precedence.
    if prefix is not None:
        settings['prefix'] = clean_webcam_text(prefix)
    suffix = clean_webcam_text(suffix)
    if suffix:
        settings['suffix'] = suffix
    query = urlencode(settings)
    return base.rstrip('/') + '/webcam?' + query


def counter_snapshot(data):
    # Minimal payload: no chapter, tasks, event IDs, or other spoilers.
    return {'available': data['available'], 'score': data['score'],
            'threshold': data['threshold']}


def unavailable(message='Warte auf Metro: Last Light Redux …'):
    return {'available': False, 'message': message, 'chapter_id': None,
            'chapter': None, 'threshold': ENDING_THRESHOLD, 'tasks': [],
            'score': None, 'positive': None, 'negative': None,
            'chapter_points': None, 'forecast': None, 'task_summary': None,
            'note': ''}


def live_snapshot(records, level):
    summary = summarize(records)
    key = (level or {}).get('chapter_id')
    if key not in CHAPTERS:
        key = None
    f = forecast(records, key)
    row = next((r for r in chapter_rows(records, key) if r['chapter_id'] == key), None)
    if f['status'] == 'reached':
        short = f"Schwelle erreicht (+{f['reserve']} Reserve)"
    elif f['status'] == 'possible':
        short = f"Theoretisch möglich · mind. {f['required_percent']} % der Restpunkte nötig"
    elif f['status'] == 'insufficient':
        short = 'Restpunkte im Katalog reichen nicht aus'
    else:
        short = (level or {}).get('reason') if key is None else f['reason']
        short = short or 'Kapitel wird noch erkannt'
    rows = chapter_tasks(records, key)
    tasks = []
    for r in rows:
        title, hint, uncertainty = format_task(r)
        tasks.append({'title': title, 'hint': hint, 'uncertainty': uncertainty,
                      'status': r['status']})
    return {
        'available': True, 'message': 'Live verbunden',
        'chapter_id': key, 'chapter': CHAPTERS.get(key, 'Nicht erkannt'),
        'threshold': ENDING_THRESHOLD, 'score': summary['ending_total'],
        'positive': summary['all_positive'], 'negative': summary['all_negative'],
        'ending': threshold_text(summary),
        'chapter_points': ({'positive': row['positive'], 'maximum': row['maximum'],
                            'negative': row['negative'], 'net': row['net']} if row else None),
        'forecast': {'status': f['status'], 'text': short,
                     'remaining_upper': f['remaining_upper'], 'missing': f['missing'],
                     'final_upper': f['final_upper']},
        'tasks': tasks, 'task_summary': chapter_task_summary(rows) if key else None,
        'note': CHAPTER_NOTES.get(key, ''),
    }


class OverlayStore:
    """Only derived JSON data is shared between the Tk UI and HTTP threads."""
    def __init__(self):
        self._lock = threading.Lock()
        self._data = unavailable()
        self._updated = time.monotonic()

    def publish(self, message):
        kind = message['kind']
        if kind == 'sample':
            data = live_snapshot(message['records'], message.get('level'))
        elif kind == 'attached':
            data = unavailable('Verbunden · lese Spielerdaten …')
        elif kind == 'unavailable':
            data = unavailable(message['message'])
        else:
            return
        with self._lock:
            self._data = data
            self._updated = time.monotonic()

    def snapshot(self):
        with self._lock:
            if self._data['available'] and time.monotonic() - self._updated > MAX_SAMPLE_AGE:
                return unavailable('Warte auf aktuelle Spieldaten …')
            return self._data

    def payload(self, *, counter=False):
        data = self.snapshot()
        if counter:
            data = counter_snapshot(data)
        return json.dumps(data, ensure_ascii=False, separators=(',', ':')).encode('utf-8')


class OverlayServer(ThreadingHTTPServer):
    daemon_threads = True
    # On Windows, reserve the port exclusively instead of permitting a second
    # process to bind the same address. No LAN interface is ever opened.
    allow_reuse_address = False

    def __init__(self, store, port=PORT):
        self.store = store
        self.resources = {path: ((ROOT / name).read_bytes(), mime)
                          for path, (name, mime) in RESOURCES.items()}
        super().__init__((HOST, port), OverlayHandler)

    def server_bind(self):
        if sys.platform == 'win32':
            import socket
            self.socket.setsockopt(socket.SOL_SOCKET, socket.SO_EXCLUSIVEADDRUSE, 1)
        super().server_bind()


class OverlayHandler(BaseHTTPRequestHandler):
    def log_message(self, fmt, *args):
        pass  # No persistent request logs.

    def setup(self):
        super().setup()
        self.connection.settimeout(4.0)

    def respond(self, code, body, mime):
        self.send_response(code)
        self.send_header('Content-Type', mime)
        self.send_header('Content-Length', str(len(body)))
        self.send_header('Cache-Control', 'no-store')
        self.send_header('X-Content-Type-Options', 'nosniff')
        self.send_header('X-Frame-Options', 'DENY')
        self.send_header('Referrer-Policy', 'no-referrer')
        self.send_header('Content-Security-Policy',
                         "default-src 'none'; script-src 'self'; style-src 'self'; "
                         "connect-src 'self'; img-src 'self'; base-uri 'none'; "
                         "form-action 'none'; frame-ancestors 'none'")
        self.end_headers()
        if body:
            try:
                self.wfile.write(body)
            except (BrokenPipeError, ConnectionResetError):
                pass

    def do_GET(self):
        allowed = {f'{HOST}:{self.server.server_port}', f'localhost:{self.server.server_port}'}
        if self.headers.get('Host', '').lower() not in allowed:
            self.respond(403, b'Forbidden', 'text/plain')
        elif self.path.partition('?')[0] == '/webcam':
            # Query parameters are interpreted and validated only by webcam.js.
            body, mime = self.server.resources['/webcam']
            self.respond(200, body, mime)
        elif self.path in self.server.resources:
            body, mime = self.server.resources[self.path]
            self.respond(200, body, mime)
        elif self.path == '/state':
            self.respond(200, self.server.store.payload(), 'application/json; charset=utf-8')
        elif self.path == '/counter-state':
            self.respond(200, self.server.store.payload(counter=True), 'application/json; charset=utf-8')
        elif self.path == '/favicon.ico':
            self.respond(204, b'', 'image/x-icon')
        else:
            self.respond(404, b'Not found', 'text/plain')


class OverlayApp:
    BG = '#171b1c'
    PANEL = '#202729'
    FG = '#e9ece8'
    MUTED = '#a5afaa'
    GREEN = '#b1dc87'

    def __init__(self, root, port=PORT, *, start_worker=True):
        self.root = root
        self.stop = threading.Event()
        self.q = queue.Queue()
        self.store = OverlayStore()
        self.server = OverlayServer(self.store, port)
        self.url = f'http://{HOST}:{self.server.server_port}/'
        self.server_thread = threading.Thread(target=self.server.serve_forever,
                                              kwargs={'poll_interval': .1}, daemon=True)
        self.server_thread.start()
        self.closed = False
        root.title('Metro – Browser Overlay')
        root.configure(bg=self.BG)
        root.resizable(False, False)
        root.protocol('WM_DELETE_WINDOW', self.close)
        panel = tk.Frame(root, bg=self.PANEL, padx=16, pady=14)
        panel.pack(fill='both', expand=True, padx=12, pady=12)
        tk.Label(panel, text='BROWSER-OVERLAY', font=('Segoe UI', 13, 'bold'),
                 bg=self.PANEL, fg=self.GREEN).pack(anchor='w')
        tk.Label(panel, text='Adresse im Webbrowser öffnen.\nIn Steam: Shift + Tab, Ingame-Browser öffnen und anheften.',
                 font=('Segoe UI', 10), bg=self.PANEL, fg=self.FG,
                 justify='left').pack(anchor='w', pady=(8, 8))
        row = tk.Frame(panel, bg=self.PANEL)
        row.pack(fill='x')
        self.address = tk.StringVar(value=self.url)
        ttk.Entry(row, textvariable=self.address, state='readonly', width=27).pack(side='left', fill='x', expand=True)
        ttk.Button(row, text='Kopieren', command=self.copy_url).pack(side='left', padx=(6, 0))
        # Dedicated OBS controls: no interaction with the captured webpage.
        tk.Frame(panel, bg='#414a4b', height=1).pack(fill='x', pady=(14, 12))
        tk.Label(panel, text='OBS-WEBCAM', font=('Segoe UI', 13, 'bold'),
                 bg=self.PANEL, fg=self.GREEN).pack(anchor='w')
        tk.Label(panel, text='Punktestand mit freiem Text davor und danach, ohne Hintergrund.\n'
                             'In OBS als Browser-Quelle hinzufügen (z. B. 640 × 128).',
                 font=('Segoe UI', 10), bg=self.PANEL, fg=self.FG,
                 justify='left').pack(anchor='w', pady=(6, 8))
        style_row = tk.Frame(panel, bg=self.PANEL)
        style_row.pack(fill='x')
        self.webcam_color = WEBCAM_DEFAULT_COLOR
        self.webcam_swatch = tk.Label(style_row, bg=self.webcam_color, width=3,
                                     relief='solid', borderwidth=1)
        self.webcam_swatch.pack(side='left', padx=(0, 5))
        ttk.Button(style_row, text='Schriftfarbe', command=self.choose_webcam_color).pack(side='left')
        tk.Label(style_row, text='Größe (px)', bg=self.PANEL, fg=self.FG,
                 font=('Segoe UI', 10)).pack(side='left', padx=(14, 5))
        self.webcam_size = tk.StringVar(value=str(WEBCAM_DEFAULT_SIZE))
        ttk.Spinbox(style_row, from_=16, to=160, increment=2, width=5,
                    textvariable=self.webcam_size).pack(side='left')
        options = tk.Frame(panel, bg=self.PANEL)
        options.pack(fill='x', pady=(4, 4))
        self.webcam_outline = tk.BooleanVar(value=True)
        tk.Checkbutton(options, text='Schwarze Kontur', variable=self.webcam_outline, bg=self.PANEL,
                       fg=self.FG, activebackground=self.PANEL,
                       activeforeground=self.FG, selectcolor=self.BG,
                       highlightthickness=0, borderwidth=0,
                       font=('Segoe UI', 10)).pack(side='left')
        self.webcam_prefix = tk.StringVar(value='')
        self.webcam_suffix = tk.StringVar(value='')
        text_fields = tk.Frame(panel, bg=self.PANEL)
        text_fields.pack(fill='x', pady=(0, 7))
        text_fields.columnconfigure(1, weight=1)
        for index, (caption, variable) in enumerate((
                ('Text davor (max. 64)', self.webcam_prefix),
                ('Text danach (max. 64)', self.webcam_suffix))):
            tk.Label(text_fields, text=caption, bg=self.PANEL, fg=self.FG,
                     font=('Segoe UI', 10)).grid(row=index, column=0, sticky='w', padx=(0, 8), pady=2)
            ttk.Entry(text_fields, textvariable=variable, width=30,
                      validate='key', validatecommand=(root.register(
                          lambda text: len(text) <= WEBCAM_MAX_TEXT), '%P')
                      ).grid(row=index, column=1, sticky='ew', pady=2)
        self.webcam_address = tk.StringVar()
        obs_row = tk.Frame(panel, bg=self.PANEL)
        obs_row.pack(fill='x')
        ttk.Entry(obs_row, textvariable=self.webcam_address, state='readonly',
                  width=35).pack(side='left', fill='x', expand=True)
        ttk.Button(obs_row, text='OBS-URL kopieren', command=self.copy_webcam_url).pack(side='left', padx=(6, 0))
        for variable in (self.webcam_size, self.webcam_prefix, self.webcam_outline, self.webcam_suffix):
            variable.trace_add('write', self.update_webcam_url)
        self.update_webcam_url()
        tk.Label(panel, text='Nach Design-Änderungen die neue URL in OBS einfügen.',
                 font=('Segoe UI', 9), bg=self.PANEL, fg=self.MUTED,
                 justify='left').pack(anchor='w', pady=(4, 0))
        self.game_status = tk.StringVar(value=self.store.snapshot()['message'])
        tk.Label(panel, textvariable=self.game_status, font=('Segoe UI', 10),
                 bg=self.PANEL, fg=self.MUTED, wraplength=355, justify='left').pack(anchor='w', pady=(10, 4))
        tk.Label(panel, text='Nur dieser PC · Keine Internetverbindung erforderlich',
                 font=('Segoe UI', 9), bg=self.PANEL, fg=self.MUTED).pack(anchor='w')
        ttk.Button(panel, text='Beenden', command=self.close).pack(anchor='e', pady=(10, 0))
        if start_worker:
            self.worker = SampleWorker(self.q, self.stop)
            self.worker.start()
            root.after(100, self.drain)

    def copy_url(self):
        self.root.clipboard_clear()
        self.root.clipboard_append(self.url)

    def update_webcam_url(self, *_):
        self.webcam_address.set(webcam_url(
            self.url, self.webcam_color, self.webcam_size.get(),
            outline=self.webcam_outline.get(), suffix=self.webcam_suffix.get(),
            prefix=self.webcam_prefix.get()))

    def choose_webcam_color(self):
        _, color = colorchooser.askcolor(color=self.webcam_color, parent=self.root,
                                        title='OBS-Schriftfarbe auswählen')
        if color:
            self.webcam_color = color
            self.webcam_swatch.configure(bg=color)
            self.update_webcam_url()

    def copy_webcam_url(self):
        self.update_webcam_url()
        self.root.clipboard_clear()
        self.root.clipboard_append(self.webcam_address.get())

    def drain(self):
        try:
            while True:
                self.store.publish(self.q.get_nowait())
        except queue.Empty:
            pass
        self.game_status.set(self.store.snapshot()['message'])
        if not self.closed:
            self.root.after(100, self.drain)

    def close(self):
        if self.closed:
            return
        self.closed = True
        self.stop.set()
        self.server.shutdown()
        self.server.server_close()
        self.server_thread.join(timeout=2)
        self.root.destroy()


def self_test():
    from urllib.request import urlopen
    from urllib.parse import parse_qs, urlsplit
    if sys.platform != 'win32' or struct.calcsize('P') != 8:
        raise RuntimeError('64-Bit-Windows erforderlich.')
    root = tk.Tk()
    root.withdraw()
    app = None
    try:
        app = OverlayApp(root, port=0, start_worker=False)
        root.update_idletasks()
        def get(path):
            with urlopen(app.url + path, timeout=4) as response:
                return response.read()
        assert root.title() == 'Metro – Browser Overlay'
        assert b'Metro Moral Tracker' in get('') and b'Browser Overlay' in get('')
        assert b'MORALPUNKTE' in get('')
        assert b'Spoiler' in get('overlay.js')
        assert b'background' in get('overlay.css')
        assert b'id="counter"' in get('webcam?color=00ff00&size=72')
        assert b'background: transparent' in get('webcam.css')
        assert b'/counter-state' in get('webcam.js')
        assert json.loads(get('counter-state')) == {'available': False, 'score': None, 'threshold': 110}
        def obs_params():
            return parse_qs(urlsplit(app.webcam_address.get()).query, keep_blank_values=True)
        assert obs_params() == {'color': ['ffffff'], 'size': ['52'], 'label': ['0'],
                                'outline': ['1'], 'prefix': ['']}
        app.webcam_color = '#e0b047'
        app.webcam_size.set('72')
        app.webcam_prefix.set('Erhalten:')
        app.webcam_outline.set(False)
        app.webcam_suffix.set('für das gute Ende & mehr')
        assert obs_params() == {'color': ['e0b047'], 'size': ['72'], 'label': ['0'],
                                'outline': ['0'], 'prefix': ['Erhalten:'],
                                'suffix': ['für das gute Ende & mehr']}
        assert b'id="counter"' in get('webcam?' + urlsplit(app.webcam_address.get()).query)
        app.webcam_prefix.set('')
        app.webcam_suffix.set('')
        assert obs_params() == {'color': ['e0b047'], 'size': ['72'], 'label': ['0'],
                                'outline': ['0'], 'prefix': ['']}
        assert not json.loads(get('state'))['available']
        app.store.publish({'kind': 'sample', 'records': [
            {'comment': 'karma_l00_1_guitar_use', 'points': 1}],
            'level': {'chapter_id': 'l00_1'}})
        sample = json.loads(get('state'))
        assert sample['score'] == 1 and sample['chapter'] == 'Sparta'
        assert json.loads(get('counter-state')) == {'available': True, 'score': 1, 'threshold': 110}
        assert any(t['status'] == 'done' and 'Gitarre' in t['hint'] for t in sample['tasks'])
        app.store.publish({'kind': 'unavailable', 'message': 'Levelwechsel'})
        assert not json.loads(get('state'))['available']
        assert not json.loads(get('counter-state'))['available']
        if sys.stdout is not None:
            print('Browser overlay self-test: local HTTP, live points, spoiler tasks, reset and webcam settings passed.', flush=True)
    finally:
        if app:
            app.close()
        else:
            root.destroy()


def main():
    if sys.platform != 'win32' or struct.calcsize('P') != 8:
        raise RuntimeError('64-Bit-Windows erforderlich.')
    root = tk.Tk()
    try:
        app = OverlayApp(root)
    except OSError as err:
        root.withdraw()
        messagebox.showerror('Metro – Browser Overlay',
                             f'Lokaler Server nicht startbar.\n\nPort {PORT} muss frei sein. '
                             f'Bitte den Testserver bzw. eine andere Overlay-Instanz beenden.\n\n{err}', parent=root)
        root.destroy()
        return 1
    root.mainloop()
    return 0


if __name__ == '__main__':
    if sys.argv[1:] == ['--self-test']:
        self_test()
    else:
        sys.exit(main())
