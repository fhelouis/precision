// FCP PRECISION · ponte verso il processo principale. Niente Node nel renderer: solo queste funzioni.
const { contextBridge, ipcRenderer, webUtils } = require('electron');
contextBridge.exposeInMainWorld('precision', {
  send: cmd => ipcRenderer.invoke('pr-send', cmd),
  open: what => ipcRenderer.invoke('pr-open', what),
  save: suggested => ipcRenderer.invoke('pr-save', suggested),
  loadSettings: () => ipcRenderer.invoke('pr-settings-load'),
  saveSettings: data => ipcRenderer.invoke('pr-settings-save', data),
  reveal: p => ipcRenderer.invoke('pr-reveal', p),
  info: () => ipcRenderer.invoke('pr-info'),
  pathForFile: f => { try { return webUtils.getPathForFile(f); } catch (e) { return ''; } },
  onEvent: fn => ipcRenderer.on('pr-event', (e, ev) => fn(ev)),
  store: name => ipcRenderer.invoke('pr-store-get', name),
  storeSet: (name, text) => ipcRenderer.invoke('pr-store-set', name, text),
  licensePost: body => ipcRenderer.invoke('pr-license-post', body),
  openUrl: u => ipcRenderer.invoke('pr-open-url', u),
  messagesText: () => ipcRenderer.invoke('pr-messages'),
  nagState: () => ipcRenderer.invoke('pr-nag-state'),
  nagDone: () => ipcRenderer.invoke('pr-nag-done'),
  account: () => ipcRenderer.invoke('pr-account-get'),
  setAccount: (email, lang) => ipcRenderer.invoke('pr-account-set', email, lang)
});
