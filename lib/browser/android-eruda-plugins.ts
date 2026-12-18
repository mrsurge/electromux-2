// The plug-in runs in the selected document's world. Its live DOM belongs to
// an opener-related blank guest, mounted alongside the trusted inspector view.
import type { BrowserWindow, WebContents, WebContentsView } from 'electron';

import { randomUUID } from 'node:crypto';
import { readFile } from 'node:fs/promises';
import { resolve } from 'node:path';

const plugins = new Map([
  ['Load Vue Plugin', 'vue'], ['Load Monitor Plugin', 'monitor'], ['Load Features Plugin', 'features'],
  ['Load Timing Plugin', 'timing'], ['Load Code Plugin', 'code'], ['Load Benchmark Plugin', 'benchmark'],
  ['Load Geolocation Plugin', 'geolocation'], ['Load Orientation Plugin', 'orientation'], ['Load Touches Plugin', 'touches']
]);

export class AndroidErudaPlugins {
  private guest?: WebContentsView;
  private parent?: BrowserWindow;
  private helper?: Promise<string>;
  private rect?: Electron.Rectangle;
  private generation = 0;
  private disposed = false;
  private readonly loaded = new Set<string>();
  constructor (private readonly target: WebContents) {}

  private initialize () {
    if (this.helper) return this.helper;
    const generation = this.generation;
    const name = 'electromux-inspector-' + randomUUID();
    this.helper = (async () => {
      const source = await readFile(resolve(process.resourcesPath, '../host-demo/eruda.js'), 'utf8');
      if (this.disposed || generation !== this.generation) throw new Error('Inspected document changed');
      const guest = this.target._createAndroidInspectorView();
      this.guest = guest;
      guest.setVisible(false);
      guest.webContents.once('destroyed', () => {
        if (generation === this.generation) this.reset();
      });
      // Publish a one-shot, non-enumerable reference from the related blank
      // document. Chromium enforces normal opener origin access here.
      const peerAgent = guest.webContents.debugger;
      peerAgent.attach('1.3');
      try {
        const reply = await peerAgent.sendCommand('Runtime.evaluate', { expression: `(() => {
        Object.defineProperty(window.opener, ${JSON.stringify(name)}, {
          value: window, configurable: true
        });
      })()` });
        if (reply.exceptionDetails) throw new Error(reply.exceptionDetails.exception?.description ?? reply.exceptionDetails.text);
      } finally {
        if (peerAgent.isAttached()) peerAgent.detach();
      }
      // Use a CommonJS wrapper to keep the application's window.eruda intact.
      const expression = `(async function () {
        const guest = window[${JSON.stringify(name)}];
        delete window[${JSON.stringify(name)}];
        if (!guest) throw new Error("The target did not open the plug-in guest");
        // Commit a document created by the target origin before mounting
        // third-party UI. Resource requests then use Chromium's ordinary
        // committed-document loader, including the target's CSP.
        const url = URL.createObjectURL(new Blob(["<!doctype html><meta charset=utf-8><body>"], {type:"text/html"}));
        try {
          guest.location.replace(url);
          const deadline = performance.now() + 10000;
          while (guest.document.URL !== url || !guest.document.body) {
            if (performance.now() > deadline) throw new Error("Inspector plug-in document did not load");
            await new Promise(done => setTimeout(done, 25));
          }
        } finally { URL.revokeObjectURL(url); }
        const doc = guest.document;
        doc.documentElement.style.height = "100%";
        doc.body.style.cssText = "margin:0;height:100%;overflow:hidden";
        const container = doc.createElement("div");
        doc.body.appendChild(container);
        const module = {exports:{}}, exports = module.exports;
        ${source}
        const eruda = module.exports;
        eruda.init({container, inline:true, tool:["snippets"]});
        container.style.cssText = "display:block;position:relative;height:100%;width:100%";
        const css = doc.createElement("style");
        css.textContent = ".eruda-tab,.eruda-nav-bar,.luna-tab{display:none!important}.eruda-tools{height:100%!important}";
        container.shadowRoot.appendChild(css);
        return eruda;
      })()`;
      const result = await this.target.debugger.sendCommand('Runtime.evaluate', {
        expression, userGesture: true, awaitPromise: true, objectGroup: 'electromux-plugins'
      });
      if (result.exceptionDetails || !result.result.objectId || !this.guest) {
        throw new Error(result.exceptionDetails?.exception?.description ?? 'Unable to open the plug-in guest');
      }
      return result.result.objectId as string;
    })().catch(error => {
      if (generation === this.generation) this.reset();
      throw error;
    });
    return this.helper;
  }

  async load (snippet: string) {
    const name = plugins.get(snippet);
    if (!name) throw new Error('Unknown Eruda plug-in');
    const generation = this.generation;
    const objectId = await this.initialize();
    const response = await this.target.debugger.sendCommand('Runtime.callFunctionOn', {
      objectId, arguments: [{ value: snippet }, { value: name }], userGesture: true,
      awaitPromise: true, returnByValue: true, functionDeclaration: `async function(snippet, name) {
        if (!this.get(name)) this.get("snippets").run(snippet);
        const deadline = Date.now() + 20000;
        while (!this.get(name)) {
          if (Date.now() > deadline) throw new Error("Eruda could not load " + name + " in the inspected page");
          await new Promise(done => setTimeout(done, 50));
        }
        this.show(name);
        return name;
      }`
    });
    if (response.exceptionDetails) throw new Error(response.exceptionDetails.exception?.description ?? response.exceptionDetails.text);
    if (generation !== this.generation) throw new Error('Inspected document changed');
    this.loaded.add(name);
    return name;
  }

  async select (name: string) {
    if (!this.loaded.has(name) || !this.helper) throw new Error('Plug-in no longer belongs to this document');
    const objectId = await this.helper;
    await this.target.debugger.sendCommand('Runtime.callFunctionOn', {
      objectId, functionDeclaration: 'function(name){this.show(name);}', arguments: [{ value: name }]
    });
  }

  layout (parent: BrowserWindow, bounds: Electron.Rectangle) {
    if (!this.guest || this.guest.webContents.isDestroyed()) return;
    if (this.parent !== parent) {
      if (this.parent && !this.parent.isDestroyed()) this.parent.contentView.removeChildView(this.guest);
      this.parent = parent;
      parent.contentView.addChildView(this.guest);
    }
    if (!this.rect || bounds.height <= 36) {
      this.guest.setVisible(false);
      return;
    }
    const y = Math.max(36, Math.min(bounds.height, Math.round(this.rect.y * bounds.width)));
    const height = Math.min(bounds.height - y, Math.max(0, Math.round(this.rect.height * bounds.width)));
    this.guest.setBounds({ x: bounds.x, y: bounds.y + y, width: bounds.width, height });
    this.guest.setVisible(height > 0);
  }

  setRect (value?: Electron.Rectangle) {
    this.rect = value && Number.isFinite(value.y) && Number.isFinite(value.height) ? value : undefined;
  }

  reset () {
    ++this.generation;
    this.helper = undefined;
    this.rect = undefined;
    this.loaded.clear();
    const guest = this.guest;
    this.guest = undefined;
    if (guest && !guest.webContents.isDestroyed()) {
      if (this.parent && !this.parent.isDestroyed()) this.parent.contentView.removeChildView(guest);
      guest.webContents.close();
    }
    this.parent = undefined;
  }

  dispose () { this.disposed = true; this.reset(); }
}
