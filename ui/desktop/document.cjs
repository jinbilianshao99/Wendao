'use strict';
const {fileURLToPath, pathToFileURL} = require('node:url');
const path = require('node:path');

// Bind privileged IPC to exactly the packaged HTML document. A fragment is a
// same-document jump (e.g. keyboard "skip to content"); not another trusted URL.
function trustedEntry(filename) {
  const entry = pathToFileURL(path.resolve(filename));
  const target = fileURLToPath(entry);
  const accepts = raw => {
    try {
      const u = new URL(raw);
      if (u.protocol !== 'file:' || u.host !== entry.host || u.username || u.password || u.search) return false;
      return fileURLToPath(u) === target;
    } catch { return false; }
  };
  return {url:entry.href, accepts};
}
module.exports = {trustedEntry};
