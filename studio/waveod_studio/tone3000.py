"""TONE3000 (https://www.tone3000.com): NAM captures and IRs picked in TONE3000's own catalog (its "Select" flow,
https://www.tone3000.com/api) and downloaded for a Clone or IR slot.

The flow is OAuth 2.0 with PKCE (S256):

1. a loopback receiver listens on 127.0.0.1 (an ephemeral port; TONE3000 accepts any loopback redirect without it
   being registered on the key);
2. the authorize page opens (prompt=select_tone, the catalog scoped to what the slot takes): the user signs in
   there and picks a tone;
3. TONE3000 redirects to http://127.0.0.1:<port>/callback?code&state&tone_id (or canceled=true / error);
4. the code becomes an access token (POST /api/v1/oauth/token, no client secret: the publishable key is public by
   design), and the tone and its models are read (GET /tones/{id}, GET /models?tone_id=);
5. a model the user then chooses is downloaded from its model_url with the token (Bearer).

The tokens live in memory only, for the flow and its downloads: every Select gives a new code, and the sign-in
itself is the TONE3000 window's (its cookies), so nothing secret is written to disk. Nothing is fetched that the
user did not ask for (TONE3000's terms: no caching or mirroring of the catalog). Requests carry a generic
User-Agent and nothing about the user or the pedal.
"""
import base64
import hashlib
import http.server
import json
import os
import re
import secrets
import ssl
import threading
import time
import urllib.error
import urllib.parse
import urllib.request

SITE = 'https://www.tone3000.com'
API = SITE + '/api/v1'
# the publishable key (client_id): "safe to include in client-side code" (TONE3000's docs); an environment
# variable may name another, for development
CLIENT_ID = os.environ.get('WAVEOD_T3K_KEY') or 't3k_pub_4meCdiX-foAh6uRszWG8LEOHA24aDdtW'
AGENT = 'waveod-Studio'
TIMEOUT = 20
WAIT_S = 15 * 60                    # a flow nobody finishes ends by itself
MAX_FILE = 64 << 20                 # a .nam is a few MB at most; an IR far less
MAX_MODELS = 300                    # one page of /models at its largest
# the catalog per slot kind: what the authorize page offers and what /models lists
SCOPES = dict(
    nam=dict(format='nam', architecture='2'),   # A2: the files hold the A2-Lite the NAM engine runs
    ir=dict(format='ir'),
)


def _tls():
    """certifi's CA list when it is there (a bundled Python may find none of the system's), else the system's"""
    try:
        import certifi
        return ssl.create_default_context(cafile=certifi.where())
    except Exception:                               # noqa: BLE001
        return ssl.create_default_context()


def b64url(raw):
    return base64.urlsafe_b64encode(raw).rstrip(b'=').decode('ascii')


def pkce():
    """(verifier, challenge): RFC 7636 S256"""
    verifier = b64url(secrets.token_bytes(32))
    return verifier, b64url(hashlib.sha256(verifier.encode('ascii')).digest())


def authorize_url(redirect, challenge, state, kind, client_id=None, api=API):
    q = dict(client_id=client_id or CLIENT_ID, redirect_uri=redirect, response_type='code',
             code_challenge=challenge, code_challenge_method='S256', state=state, prompt='select_tone',
             preview='true', **SCOPES[kind])
    return api + '/oauth/authorize?' + urllib.parse.urlencode(q)


def parse_callback(query, state):
    """the redirect's query, judged: dict(outcome='ok', code, tone_id) / ('canceled', code?) / ('error', error)"""
    q = {k: v[0] for k, v in urllib.parse.parse_qs(query, keep_blank_values=True).items()}
    code = q.get('code') or ''
    if q.get('error'):
        return dict(outcome='error', error=q['error'][:120])
    if q.get('canceled') == 'true' and not q.get('tone_id'):
        return dict(outcome='canceled')
    if not code or not secrets.compare_digest(q.get('state') or '', state):
        return dict(outcome='error', error='state_mismatch')
    tone = q.get('tone_id') or ''
    if not tone.isdigit():
        return dict(outcome='error', error='no_tone_id')
    return dict(outcome='ok', code=code, tone_id=int(tone))


def safe_name(name, fallback):
    """a file name from a URL or a model's name, without anything a path could do"""
    n = re.sub(r'[^\w .()+-]', '_', os.path.basename(str(name or '')), flags=re.UNICODE).strip(' .')
    return n[:96] or fallback


class _Redirects(urllib.request.HTTPRedirectHandler):
    """redirects as a browser's fetch() follows them: the Authorization header goes no further than the host it was
    meant for (a model_url answered from storage elsewhere gets no token)"""

    def redirect_request(self, req, fp, code, msg, headers, newurl):
        new = super().redirect_request(req, fp, code, msg, headers, newurl)
        if new is not None and urllib.parse.urlparse(newurl).netloc != urllib.parse.urlparse(req.full_url).netloc:
            new.remove_header('Authorization')
        return new


def _opener():
    return urllib.request.build_opener(_Redirects, urllib.request.HTTPSHandler(context=_tls()))


class Error(Exception):
    """a TONE3000 request that failed; str() is the server's error code or the HTTP status"""


class Session:
    """an access token and what it can read (the REST endpoints the Select flow needs)"""

    def __init__(self, tokens, redirect, client_id=None, api=API):
        self.client_id = client_id or CLIENT_ID
        self.api = api
        self.redirect = redirect
        self._set(tokens)
        self._lock = threading.Lock()

    def _set(self, t):
        self.access = t['access_token']
        self.refresh_token = t.get('refresh_token') or ''
        self.expires = time.time() + float(t.get('expires_in') or 3600)

    @staticmethod
    def _post(url, form):
        req = urllib.request.Request(url, data=urllib.parse.urlencode(form).encode('ascii'), method='POST',
                                     headers={'User-Agent': AGENT, 'Accept': 'application/json',
                                              'Content-Type': 'application/x-www-form-urlencoded'})
        try:
            with urllib.request.urlopen(req, timeout=TIMEOUT, context=_tls()) as r:
                return json.loads(r.read().decode('utf-8'))
        except urllib.error.HTTPError as e:
            raise Error(_error_of(e)) from None

    @classmethod
    def exchange(cls, code, verifier, redirect, client_id=None, api=API):
        """the authorization code for tokens"""
        cid = client_id or CLIENT_ID
        t = cls._post(api + '/oauth/token', dict(grant_type='authorization_code', code=code, code_verifier=verifier,
                                                 redirect_uri=redirect, client_id=cid))
        if not t.get('access_token'):
            raise Error('token_exchange_failed')
        return cls(t, redirect, cid, api)

    def _refresh(self):
        if not self.refresh_token:
            raise Error('session_expired')
        self._set(self._post(self.api + '/oauth/token', dict(grant_type='refresh_token',
                                                             refresh_token=self.refresh_token,
                                                             client_id=self.client_id)))

    def _open(self, url, accept='application/json', retry=True):
        with self._lock:
            if time.time() > self.expires - 60:
                self._refresh()
            token = self.access
        req = urllib.request.Request(url, headers={'User-Agent': AGENT, 'Accept': accept,
                                                   'Authorization': 'Bearer ' + token})
        try:
            return _opener().open(req, timeout=TIMEOUT)
        except urllib.error.HTTPError as e:
            if e.code == 401 and retry:
                with self._lock:
                    self._refresh()
                return self._open(url, accept, False)
            raise Error(_error_of(e)) from None

    def get(self, path, **query):
        q = {k: v for k, v in query.items() if v is not None}
        url = self.api + path + ('?' + urllib.parse.urlencode(q) if q else '')
        with self._open(url) as r:
            return json.loads(r.read().decode('utf-8'))

    def tone(self, tone_id, kind):
        arch = SCOPES[kind].get('architecture')
        return self.get('/tones/%d' % int(tone_id), architecture=arch)

    def models(self, tone_id, kind):
        """the tone's models in its page's order (the first MAX_MODELS)"""
        arch = SCOPES[kind].get('architecture')
        d = self.get('/models', tone_id=int(tone_id), architecture=arch, page=1, page_size=MAX_MODELS)
        return list(d.get('data') or [])

    def download(self, url, folder, fallback):
        """a model's file (model_url, Bearer) into `folder`; its path"""
        if not (str(url).startswith('https://') or self.api.startswith('http://127.0.0.1:')):  # the tests' fake API
            raise Error('bad_model_url')
        with self._open(url, accept='*/*') as r:
            name = safe_name(urllib.parse.unquote(urllib.parse.urlparse(r.geturl()).path), fallback)
            size = int(r.headers.get('Content-Length') or 0)
            if size > MAX_FILE:
                raise Error('file_too_large')
            data = r.read(MAX_FILE + 1)
        if len(data) > MAX_FILE:
            raise Error('file_too_large')
        if not os.path.splitext(name)[1]:
            name += os.path.splitext(fallback)[1]
        os.makedirs(folder, exist_ok=True)
        path = os.path.join(folder, name)
        tmp = path + '.part'
        with open(tmp, 'wb') as f:
            f.write(data)
        os.replace(tmp, path)
        return path


def _error_of(e):
    """an HTTPError's OAuth/REST error code when its body has one, else 'http_<status>'"""
    try:
        d = json.loads(e.read().decode('utf-8'))
        if isinstance(d, dict):
            v = d.get('error')
            if isinstance(v, dict):
                v = v.get('code') or v.get('message')
            if v:
                return str(v)[:120]
    except Exception:                               # noqa: BLE001
        pass
    return 'http_%d' % e.code


# ---------------------------------------------------------------------------------------------- the loopback receiver
PAGE = ('<!doctype html><html><head><meta charset="utf-8"><title>waveod Studio</title><style>'
        'body{margin:0;min-height:100vh;display:flex;align-items:center;justify-content:center;background:#0A0A09;'
        'color:#EDEBE6;font:16px/1.5 "Segoe UI",-apple-system,Helvetica,Arial,sans-serif}main{text-align:center;'
        'padding:32px}h1{font-size:22px;margin:0 0 8px}p{margin:0;opacity:.7}</style></head><body><main>'
        '<h1>%s</h1><p>%s</p></main></body></html>')


class Receiver:
    """a one-shot HTTP server on 127.0.0.1 for the redirect: the first GET /callback is handed to on_query (in the
    server's thread) after its answer page went out; anything else (a favicon...) gets a 404 and changes nothing"""

    def __init__(self, on_query, title='waveod Studio', message='You can close this window.'):
        recv = self
        self.done = False

        class Handler(http.server.BaseHTTPRequestHandler):
            def do_GET(self):                       # noqa: N802 - http.server's name
                path, _, query = self.path.partition('?')
                if path != '/callback' or recv.done:
                    self.send_response(404)
                    self.send_header('Content-Length', '0')
                    self.end_headers()
                    return
                recv.done = True
                body = (PAGE % (title, message)).encode('utf-8')
                self.send_response(200)
                self.send_header('Content-Type', 'text/html; charset=utf-8')
                self.send_header('Content-Length', str(len(body)))
                self.send_header('Cache-Control', 'no-store')
                self.end_headers()
                self.wfile.write(body)
                self.wfile.flush()
                threading.Thread(target=on_query, args=(query,), daemon=True).start()

            def log_message(self, *_):
                pass

        self.server = http.server.HTTPServer(('127.0.0.1', 0), Handler)
        self.redirect = 'http://127.0.0.1:%d/callback' % self.server.server_address[1]
        threading.Thread(target=self.server.serve_forever, kwargs=dict(poll_interval=0.2), daemon=True).start()

    def close(self):
        threading.Thread(target=self._stop, daemon=True).start()   # shutdown() waits for serve_forever's loop

    def _stop(self):
        try:
            self.server.shutdown()
            self.server.server_close()
        except Exception:                           # noqa: BLE001
            pass


# ----------------------------------------------------------------------------------------------------- the flow
class Flow:
    """one Select flow: begin() opens the catalog (open_page(url) shows it: a window of the app, or the browser);
    state() is what the page polls. States: waiting (the catalog is open), loading (a tone was picked: reading it),
    tone (the tone and its models), canceled, error (error: a code)."""

    def __init__(self, kind, folder, client_id=None, api=API, page_texts=None):
        if kind not in SCOPES:
            raise ValueError(kind)
        self.kind = kind
        self.folder = folder
        self.client_id = client_id or CLIENT_ID
        self.api = api
        self._verifier, challenge = pkce()
        self._state = b64url(secrets.token_bytes(16))
        self._lock = threading.Lock()
        self._status = dict(state='waiting')
        self.session = None
        self.on_end = None                          # called once when the flow leaves 'waiting' (closes the window)
        self._deadline = time.time() + WAIT_S
        self.receiver = Receiver(self._callback, *(page_texts or ()))
        self.url = authorize_url(self.receiver.redirect, challenge, self._state, kind, self.client_id, api)

    def state(self):
        with self._lock:
            if self._status['state'] == 'waiting' and time.time() > self._deadline:
                self._end(dict(state='canceled'))
            return dict(self._status)

    def cancel(self):
        """the window was closed or the user gave up: canceled, unless it is already past waiting"""
        with self._lock:
            if self._status['state'] == 'waiting':
                self._end(dict(state='canceled'))

    def close(self):
        self.cancel()
        self.receiver.close()

    def _end(self, status):
        """leave 'waiting' (the lock held)"""
        self._status = status
        cb, self.on_end = self.on_end, None
        if cb:
            threading.Thread(target=cb, daemon=True).start()

    def _callback(self, query):
        r = parse_callback(query, self._state)
        with self._lock:
            if self._status['state'] != 'waiting':
                return
            if r['outcome'] != 'ok':
                self._end(dict(state=r['outcome'], error=r.get('error', '')))
                return
            self._end(dict(state='loading'))
        self.receiver.close()
        try:
            self.session = Session.exchange(r['code'], self._verifier, self.receiver.redirect, self.client_id,
                                            self.api)
            tone = self.session.tone(r['tone_id'], self.kind)
            models = self.session.models(r['tone_id'], self.kind)
            status = dict(state='tone', tone=tone_view(tone), models=[model_view(m) for m in models])
        except Error as e:
            status = dict(state='error', error=str(e))
        except (OSError, ValueError) as e:
            status = dict(state='error', error=str(e) or e.__class__.__name__)
        with self._lock:
            self._status = status

    def download(self, model_id):
        """a model of the picked tone, downloaded; its path"""
        with self._lock:
            st = self._status
        if st.get('state') != 'tone' or self.session is None:
            raise Error('no_tone')
        m = next((m for m in st['models'] if m['id'] == int(model_id)), None)
        if m is None:
            raise Error('no_model')
        ext = '.nam' if self.kind == 'nam' else '.wav'
        fallback = safe_name(m['name'], 'model-%d' % m['id'])
        if not fallback.lower().endswith(ext):
            fallback += ext
        return self.session.download(m['url'], os.path.join(self.folder, str(st['tone']['id'])), fallback)


def _s(v, n=400):
    return str(v)[:n] if v is not None else ''


def tone_view(t):
    """what the page shows of a tone (TONE3000's design rules: the creator, gear, format, license; a link back)"""
    u = t.get('user') or {}
    imgs = [i for i in (t.get('images') or []) if isinstance(i, str) and i.startswith('https://')]
    return dict(id=int(t.get('id') or 0), title=_s(t.get('title'), 120), description=_s(t.get('description'), 600),
                gear=_s(t.get('gear'), 30), format=_s(t.get('format'), 20), license=_s(t.get('license'), 20),
                url=_s(t.get('url')), image=imgs[0] if imgs else '',
                sizes=[_s(s, 20) for s in t.get('sizes') or []],
                makes=[_s((m or {}).get('name'), 60) for m in t.get('makes') or []][:6],
                creator=_s(u.get('display_name') or u.get('username'), 60), username=_s(u.get('username'), 60),
                avatar=_s(u.get('avatar_url')) if str(u.get('avatar_url') or '').startswith('https://') else '',
                creator_url=_s(u.get('url')), verified=bool(u.get('is_verified')))


def model_view(m):
    return dict(id=int(m.get('id') or 0), name=_s(m.get('name'), 120), size=_s(m.get('size'), 20),
                arch=m.get('architecture_version'), url=_s(m.get('model_url'), 1000))


def is_site_url(url):
    """a page of TONE3000's own site (a tone, a creator, the home page): the only links the page may open"""
    p = urllib.parse.urlparse(str(url or ''))
    return p.scheme == 'https' and p.hostname in ('www.tone3000.com', 'tone3000.com')
