// exe_icon.cjs PROGRAM.exe ICON.ico VERSION: puts the icon, the name and the version into a Windows program.
const fs = require('node:fs');
const {load} = require(require.resolve('resedit/cjs', {paths: [process.env.NODE_PATH, process.cwd() + '/' + process.env.NODE_PATH]}));
(async () => {
  const {NtExecutable, NtExecutableResource, Data, Resource} = await load();
  const [file, icon, version] = process.argv.slice(2), exe = NtExecutable.from(fs.readFileSync(file)), res = NtExecutableResource.from(exe);
  const group = Resource.IconGroupEntry.fromEntries(res.entries)[0];
  Resource.IconGroupEntry.replaceIconsForResource(res.entries, group.id, group.lang, Data.IconFile.from(fs.readFileSync(icon)).icons.map(i => i.data));
  const info = Resource.VersionInfo.fromEntries(res.entries)[0], [major, minor, patch] = version.split('.').map(Number);
  info.setFileVersion(major, minor, patch, 0); info.setProductVersion(major, minor, patch, 0);
  for (const lang of info.getAllLanguagesForStringValues())
    info.setStringValues(lang, {ProductName: 'M Librarian', FileDescription: 'M Librarian', CompanyName: 'De-Pattern', OriginalFilename: 'M Librarian.exe', InternalName: 'M Librarian'});
  info.outputToResourceEntries(res.entries); res.outputResource(exe); fs.writeFileSync(file, Buffer.from(exe.generate()));
})();
