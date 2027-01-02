// The login page. The form posts to /api/login without any script; this only explains why the
// last attempt failed (the modem redirects back with ?error=), puts the cursor in the form and
// shows the call in progress.
import {formatDuration} from './status.js';

const messages = {
    invalid: 'Invalid username or password.',
    wait: 'Too many attempts. Wait a second, then try again.',
    busy: 'Too many browsers are logged in. Log out in another browser, or try again later.',
    unavailable: 'The modem could not record the login. Try again.',
};

export function loginError(search) {
    const code = new URLSearchParams(search).get('error');
    return code !== null && Object.hasOwn(messages, code) ? messages[code] : null;
}

export function startLogin({document, location, history}) {
    const text = loginError(location.search);
    const error = document.getElementById('login-error');
    if (text) {
        error.textContent = text;
        error.hidden = false;
        for (const id of ['username', 'password']) {
            document.getElementById(id).setAttribute('aria-describedby', 'login-error');
        }
        // A reload should not repeat an old error.
        history.replaceState(null, '', location.pathname);
    }
    document.getElementById('username').focus();
}

const CALL_TYPES = {telnet: 'Telnet', raw: 'Raw TCP', ssh: 'SSH', ppp: 'PPP', slip: 'SLIP'};
const POLL_MS = 5000, TIMEOUT_MS = 4000;

/** GET /api/call -> what the box shows, or null when the modem is not online. */
export function describeLoginCall(call) {
    if (call?.online !== true) return null;
    return {
        seconds: Number.isFinite(call.seconds) ? call.seconds : NaN,
        dialled: call.incoming ? 'Incoming call' : String(call.dialled || '—'),
        type: Object.hasOwn(CALL_TYPES, call.mode) ? CALL_TYPES[call.mode] : 'Unknown',
        ip: String(call.ip || ''),
    };
}

// Asks the modem every five seconds while the page is visible and counts the seconds between.
export function startCallStatus({document, fetch, now, setInterval}) {
    const element = id => document.getElementById(id);
    let call = null, at = 0, asked = -Infinity, asking = false;
    const showTime = () => {
        element('login-call-time').textContent = formatDuration(call.seconds + (now() - at) / 1000);
    };
    const show = next => {
        call = next;
        at = now();
        if (call) {
            element('login-call-dialled').textContent = call.dialled;
            element('login-call-type').textContent = call.type;
            element('login-call-ip').textContent = call.ip;
            element('login-call-ip').hidden = element('login-call-ip-label').hidden = !call.ip;
            showTime();
        }
        element('login-call').hidden = !call;
    };
    const ask = async () => {
        asking = true;
        asked = now();
        try {
            const reply = await fetch('api/call', {cache: 'no-store', signal: AbortSignal.timeout(TIMEOUT_MS)});
            show(reply.ok ? describeLoginCall(await reply.json()) : null);
        } catch {
            show(null);  // no answer: an old call must not look current
        } finally {
            asking = false;
        }
    };
    const tick = () => {
        if (document.hidden) return undefined;
        if (call) showTime();
        return !asking && now() - asked >= POLL_MS ? ask() : undefined;
    };
    setInterval(tick, 1000);
    document.addEventListener('visibilitychange', tick);
    return tick();
}

if (globalThis.document) {
    startLogin(globalThis);
    startCallStatus({document, fetch: (...args) => fetch(...args), now: () => performance.now(),
        setInterval: (...args) => setInterval(...args)});
}
