// Portable upstream WebContents navigation helpers, shared by native backends.
import { app } from 'electron/main';
import * as path from 'path';
import * as url from 'url';

export function loadFile (
  this: Electron.WebContents,
  filePath: string,
  options: Electron.LoadFileOptions = {}
) {
  if (typeof filePath !== 'string') {
    throw new TypeError('Must pass filePath as a string');
  }
  const { query, search, hash } = options;

  return this.loadURL(
    url.format({
      protocol: 'file',
      slashes: true,
      pathname: path.resolve(app.getAppPath(), filePath),
      query,
      search,
      hash
    })
  );
}
