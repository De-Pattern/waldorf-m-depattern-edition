// M Librarian as a desktop app: the same page, with MIDI allowed for it and nothing else.
const {app, BrowserWindow, session, shell} = require('electron');
const path = require('node:path');
const MIDI = new Set(['midi', 'midiSysex']);
app.whenReady().then(() => {
  session.defaultSession.setPermissionRequestHandler((_, permission, answer) => answer(MIDI.has(permission)));
  session.defaultSession.setPermissionCheckHandler((_, permission) => MIDI.has(permission));
  const w = new BrowserWindow({width: 1360, height: 900, minWidth: 760, backgroundColor: '#0b0708', autoHideMenuBar: true, title: 'M Librarian', icon: path.join(__dirname, 'icon.png'),
    webPreferences: {contextIsolation: true, nodeIntegration: false, sandbox: true}});
  w.webContents.setWindowOpenHandler(({url}) => {
    // The links of the page open in the browser of the computer, and only those.
    if (/^https:\/\/(github\.com\/De-Pattern|de-pattern\.github\.io)\/waldorf-m-depattern-edition(\/|$)/.test(url)) shell.openExternal(url);
    return {action: 'deny'};
  });
  w.webContents.on('will-navigate', event => event.preventDefault());
  w.loadFile(path.join(__dirname, 'm-librarian.html'));
});
app.on('window-all-closed', () => app.quit());
