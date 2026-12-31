// M Librarian as a desktop app: the same page, with MIDI allowed for it and nothing else. The patcher opens in a window of its
// own: the newest one from the site, or the one that came with the app when there is no connection.
const {app, BrowserWindow, session, shell} = require('electron');
const path = require('node:path');
const MIDI = new Set(['midi', 'midiSysex']);
const SITE = 'https://de-pattern.github.io/waldorf-m-depattern-edition/', PATCHER = `${SITE}patcher.html`;
// The links that open in the browser of the computer, and only those.
const outside = url => { if (/^https:\/\/((github\.com\/De-Pattern|de-pattern\.github\.io)\/waldorf-m-depattern-edition(\/|$)|(github\.com\/brandon-tallent|brandon-tallent\.github\.io)\/waldorf-m-tallent-edition(\/|$)|waldorfmusic\.com\/)/.test(url)) shell.openExternal(url); };
const look = {backgroundColor: '#0b0708', autoHideMenuBar: true, icon: path.join(__dirname, 'icon.png'),
  webPreferences: {contextIsolation: true, nodeIntegration: false, sandbox: true}};
let patcher = null;
function openPatcher(librarian) {
  if (patcher) return patcher.focus();
  patcher = new BrowserWindow({...look, width: 1000, height: 900, minWidth: 420, title: 'Depattern fw patcher'});
  patcher.on('closed', () => { patcher = null; });
  patcher.webContents.setWindowOpenHandler(({url}) => { outside(url); return {action: 'deny'}; });
  patcher.webContents.on('will-navigate', (event, url) => {
    event.preventDefault();
    if (url === SITE || url.startsWith('file:')) librarian.focus(); else outside(url);
  });
  patcher.webContents.once('did-fail-load', () => patcher?.loadFile(path.join(__dirname, 'patcher.html')));
  patcher.loadURL(PATCHER).catch(() => {});
}
app.whenReady().then(() => {
  session.defaultSession.setPermissionRequestHandler((_, permission, answer) => answer(MIDI.has(permission)));
  session.defaultSession.setPermissionCheckHandler((_, permission) => MIDI.has(permission));
  const w = new BrowserWindow({...look, width: 1360, height: 900, minWidth: 760, title: 'M Librarian'});
  w.webContents.setWindowOpenHandler(({url}) => {
    if (url === PATCHER) openPatcher(w); else outside(url);
    return {action: 'deny'};
  });
  w.webContents.on('will-navigate', event => event.preventDefault());
  w.loadFile(path.join(__dirname, 'm-librarian.html'));
});
app.on('window-all-closed', () => app.quit());
