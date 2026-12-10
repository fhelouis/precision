// FCP PRECISION · email obbligatoria (app e plugin). Al primo avvio una finestra chiede l'email; senza un'email
// valida PRECISION non si usa (app: il servizio audio non riceve comandi; plugin: audio in bypass).
// L'email sta in account.json, condiviso da app e plugin (P.account / P.setAccount: main.js o WebEditor.mm).
// Si cambia da Informazioni (logo PRECISION).
'use strict';
let ACCOUNT = { email: '', valid: false };

Object.assign(IT, {
  'Enter your email to use PRECISION': 'Inserisci la tua email per usare PRECISION',
  'PRECISION is free. To use it, enter your email address: you only need to do it once for the app and the plug-ins.':
    'PRECISION è gratuito. Per usarlo inserisci il tuo indirizzo email: basta farlo una volta per l\'app e i plugin.',
  'Your email is registered by Feliciano Chiriaco Plugins and added to the FCP mailing list for updates; unsubscribe anytime with the link in every email.':
    'La tua email viene registrata da Feliciano Chiriaco Plugins e aggiunta alla mailing list FCP per gli aggiornamenti; puoi disiscriverti quando vuoi con il link presente in ogni email.',
  'Your email': 'La tua email', 'Change email': 'Cambia email', 'Email': 'Email', 'Change': 'Cambia', 'Cancel': 'Annulla',
  'Saved. No internet connection: the registration will be completed next time.':
    'Salvata. Nessuna connessione a internet: la registrazione verrà completata la prossima volta.',
  'The server did not accept your email: please enter it again.': 'Il server non ha accettato la tua email: inseriscila di nuovo.',
});

const EMAIL_RE = /^[^\s@]+@[^\s@]+\.[^\s@]+$/;  // la stessa regola di account.js e Account.cpp

async function loadAccount() {
  try { if (P.account) ACCOUNT = Object.assign({ email: '', valid: false }, await P.account()); } catch (e) {}
  return ACCOUNT;
}

// Finestra dell'email. cancelable: dalle Informazioni (cambio email); altrimenti non si chiude senza un'email valida.
function showEmailGate({ cancelable = false, message = '' } = {}) {
  document.querySelector('.ovl.email')?.remove();
  return new Promise(done => {
    const d = overlay('nag email'), c = el('div', 'ncard');
    c.innerHTML = `<img class="nlogo" src="logo.svg" alt=""><h2>${T(cancelable ? 'Change email' : 'Enter your email to use PRECISION')}</h2>
      <p>${T('PRECISION is free. To use it, enter your email address: you only need to do it once for the app and the plug-ins.')}</p>
      <div class="lrow"><input type="email" class="lem" autocomplete="email" placeholder="${T('Your email')}" value="${esc(ACCOUNT.email || (typeof LIC !== 'undefined' && LIC && LIC.email) || '')}">
        <button class="primary go">${T('Continue')}</button>${cancelable ? `<button class="ghost no">${T('Cancel')}</button>` : ''}</div>
      <div class="lmsg${message ? ' bad' : ''}">${esc(message)}</div>
      <p class="dim">${T('Your email is registered by Feliciano Chiriaco Plugins and added to the FCP mailing list for updates; unsubscribe anytime with the link in every email.')}</p>`;
    d.append(c);
    const inp = c.querySelector('.lem'), go = c.querySelector('.go'), msg = c.querySelector('.lmsg');
    const close = ok => { d.remove(); done(ok); };
    if (cancelable) c.querySelector('.no').onclick = () => close(false);
    go.onclick = async () => {
      const email = String(inp.value || '').trim().toLowerCase();
      if (!EMAIL_RE.test(email)) { msg.className = 'lmsg bad'; msg.textContent = T('Invalid email address.'); inp.focus(); return; }
      go.disabled = true; inp.disabled = true; go.textContent = T('Checking…'); msg.className = 'lmsg'; msg.textContent = '';
      let r = null;
      try { r = P.setAccount ? await P.setAccount(email, LANG.cur) : { ok: false, error: 'failed' }; } catch (e) { r = null; }
      go.disabled = false; inp.disabled = false; go.textContent = T('Continue');
      if (r && r.ok) {
        ACCOUNT = { email, valid: true };
        if (r.offline) toast(T('Saved. No internet connection: the registration will be completed next time.'));
        close(true);
      } else { msg.className = 'lmsg bad'; msg.textContent = T('Invalid email address.'); inp.focus(); }
    };
    inp.addEventListener('keydown', e => { if (e.key === 'Enter') go.onclick(); else if (e.key === 'Escape' && cancelable) close(false); e.stopPropagation(); });
    // senza email la finestra resta: niente scorciatoie da tastiera (Spazio, B, 1-6) sotto di lei
    d.addEventListener('keydown', e => { if (!cancelable) e.stopPropagation(); });
    setTimeout(() => inp.focus(), 50);
  });
}

// Prima di tutto il resto (sostegno, guida): finche' non c'e' un'email valida la finestra resta aperta.
async function ensureAccount() {
  // host senza le funzioni dell'email (plugin vecchio ancora caricato nella DAW): non si blocca niente
  if (!P.account || !P.setAccount) return;
  await loadAccount();
  // email gia' data nella licenza (Informazioni): si usa quella, senza chiederla di nuovo
  const le = LIC && String(LIC.email || '').trim().toLowerCase();
  if (!ACCOUNT.valid && le && EMAIL_RE.test(le)) {
    try { const r = await P.setAccount(le, LANG.cur); if (r && r.ok) await loadAccount(); } catch (e) {}
  }
  for (let n = 0; !ACCOUNT.valid; n++) {
    if (await showEmailGate()) {
      await loadAccount();
      if (!ACCOUNT.valid && n >= 1) { ACCOUNT.valid = true; break; }  // file non scrivibile: non si chiede all'infinito
    }
  }
}

// Riga "Email" nelle Informazioni, con il pulsante per cambiarla
function accountRow() {
  return `<tr><th>${T('Email')}</th><td><span class="acem">${esc(ACCOUNT.email || '—')}</span> · <a class="acchg">${T('Change')}</a></td></tr>`;
}
function bindAccountRow(card) {
  const a = card.querySelector('.acchg');
  if (!a) return;
  a.onclick = async () => {
    if (await showEmailGate({ cancelable: true })) { const s = card.querySelector('.acem'); if (s) s.textContent = ACCOUNT.email; }
  };
}

// L'app avvisa se il server, all'avvio, non accetta piu' l'email salvata
function onAccountEvent(ev) {
  if (ev && ev.valid === false) {
    ACCOUNT = { email: '', valid: false };
    const g = document.querySelector('.ovl.email'), open = g && !g.querySelector('.no') && g.querySelector('.lmsg');
    // finestra obbligatoria gia' aperta: solo il messaggio
    if (open) { open.className = 'lmsg bad'; open.textContent = T('The server did not accept your email: please enter it again.'); return; }
    showEmailGate({ message: T('The server did not accept your email: please enter it again.') }).then(() => loadAccount());
  }
}
