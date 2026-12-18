import {
  openGuestWindow,
  makeWebPreferences,
  parseContentTypeFormat
} from '@electron/internal/browser/guest-window-manager';
import { AndroidErudaPlugins } from '@electron/internal/browser/android-eruda-plugins';
import { IpcMainImpl } from '@electron/internal/browser/ipc-main-impl';
import { parseFeatures } from '@electron/internal/browser/parse-features-string';
import * as deprecate from '@electron/internal/common/deprecate';

import { BrowserWindow, webFrameMain, dialog } from 'electron/main';
import type { BrowserWindowConstructorOptions, MessageBoxOptions } from 'electron/main';

import { loadFile } from '@electron/internal/browser/api/web-contents-navigation';
import { initializeNavigationHistory } from '@electron/internal/browser/api/web-contents-history';
// session is not used here, the purpose of the import is to make sure session
// is initialized before the webContents module.
import '@electron/internal/browser/api/session';

// JavaScript implementations of WebContents.
const binding = process._linkedBinding('electron_browser_web_contents');
const { WebContents } = binding as { WebContents: { prototype: Electron.WebContents } };

if (process.platform === 'android') {
  type Session = { view: Electron.WebContentsView; parent: Electron.BrowserWindow; close: () => void };
  const inspectors = new WeakMap<Electron.WebContents, Session>();
  Object.defineProperty(WebContents.prototype, 'devToolsWebContents', {
    get (this: Electron.WebContents) { return inspectors.get(this)?.view.webContents ?? null; }
  });
  WebContents.prototype.isDevToolsOpened = function () { return inspectors.has(this); };
  WebContents.prototype.isDevToolsFocused = function () { return inspectors.get(this)?.parent.isFocused() ?? false; };
  WebContents.prototype.closeDevTools = function () { inspectors.get(this)?.close(); };
  WebContents.prototype.openDevTools = function (options) {
    const existing = inspectors.get(this);
    if (existing) {
      if (options?.activate !== false) {
        if (existing.parent.isMinimized()) existing.parent.restore();
        existing.parent.focus();
      }
      return;
    }
    const { WebContentsView, ipcMain } = require('electron') as typeof Electron.Main;
    const target = this;
    const agent = target.debugger;
    const owner = BrowserWindow.fromWebContents(target) ?? BrowserWindow.getAllWindows().find(
      win => win.contentView.children.some(child => child instanceof WebContentsView && child.webContents === target)
    );
    const createWindow = () => {
      const window = new BrowserWindow({
        title: options?.title || 'Eruda', width: 480, height: 520, show: false, frame: false,
        presentationHints: { role: 'document', presentation: 'floating' }
      } as BrowserWindowConstructorOptions);
      window.removeMenu();
      window.on('always-on-top-changed', () => publishHeader());
      return window;
    };
    agent.attach('1.3');
    let floating = !owner || options?.mode === 'detach' ? createWindow() : null;
    const parent = floating ?? owner!;
    const view = new WebContentsView({ webPreferences: { sandbox: true, contextIsolation: true, nodeIntegration: false,
      preload: require('node:path').resolve(process.resourcesPath, '../host-demo/inspector-preload.cjs') } });
    const ui = view.webContents;
    const channel = 'electromux-inspector-' + target.id;
    const url = 'file:///android_asset/inspector.html?target=' + target.id;
    const plugins = new AndroidErudaPlugins(target);
    let collapsed = false;
    const headerHeight = 36;
    function headerState () {
      return { floating: Boolean(floating), collapsed, pinned: floating?.isAlwaysOnTop() ?? false, canDock: Boolean(owner) };
    }
    function publishHeader () {
      if (!ui.isDestroyed()) ui.send('electromux-inspector-event', 'Electromux.header', headerState());
    }
    let closed = false;
    const state: Session = { view, parent, close };
    function layout () {
      const [width, available] = state.parent.getContentSize();
      const height = collapsed ? Math.min(headerHeight, available) : floating ? available : Math.ceil(available / 2);
      const bounds = { x: 0, y: available - height, width, height };
      view.setBounds(bounds);
      plugins.layout(state.parent, bounds);
    }
    let invalidateHelper: (() => void) | undefined;
    function message (_event: Electron.Event, method: string, data: unknown) {
      if (method === 'Page.frameNavigated' && !(data as { frame: { parentId?: string } }).frame.parentId) invalidateHelper?.();
      if (['Runtime.consoleAPICalled', 'Runtime.exceptionThrown', 'Network.requestWillBeSent', 'Network.responseReceived', 'Network.responseReceivedExtraInfo', 'Network.loadingFailed', 'Network.loadingFinished', 'Page.frameNavigated', 'DOM.documentUpdated', 'DOM.childNodeInserted', 'DOM.childNodeRemoved', 'DOM.attributeModified', 'DOM.attributeRemoved', 'DOM.characterDataModified', 'Overlay.inspectNodeRequested'].includes(method)) {
        ui.send('electromux-inspector-event', method, data);
      }
    }
    function close () {
      if (closed) return;
      closed = true;
      inspectors.delete(target);
      plugins.dispose();
      ipcMain.removeHandler(channel);
      agent.removeListener('message', message);
      agent.removeListener('detach', close);
      if (agent.isAttached()) agent.detach();
      target.removeListener('destroyed', close);
      owner?.removeListener('closed', close);
      state.parent.removeListener('resize', layout);
      if (!state.parent.isDestroyed()) state.parent.contentView.removeChildView(view);
      if (!ui.isDestroyed()) ui.close();
      if (floating && !floating.isDestroyed()) floating.destroy();
      if (!target.isDestroyed()) target.emit('devtools-closed');
    }
    inspectors.set(target, state);
    try {
      target.once('destroyed', close);
      agent.once('detach', close);
      owner?.once('closed', close);
      floating?.once('closed', close);
      ui.once('destroyed', close);
      ui.once('render-process-gone', close);
      ui.setWindowOpenHandler(() => ({ action: 'deny' }));
      ui.on('will-navigate', event => event.preventDefault());
      parent.contentView.addChildView(view);
      parent.on('resize', layout);
      layout();
      // Snippets execute in the selected page's main world, just as upstream
      // Eruda does. Keep its helper in a CDP object group scoped to this
      // attachment. A new document receives a new helper only on demand.
      let snippetHelper: Promise<string> | undefined;
      invalidateHelper = () => {
        snippetHelper = undefined;
        plugins.reset();
        if (!ui.isDestroyed()) ui.send('electromux-inspector-event', 'Electromux.documentChanged', {});
      };
      const runSnippet = async (name: string) => {
        if (!snippetHelper) {
          snippetHelper = (async () => {
            const source = await require('node:fs/promises').readFile(
              require('node:path').resolve(process.resourcesPath, '../host-demo/eruda.js'), 'utf8');
            const expression = '(function () { const module={exports:{}},exports=module.exports;\n' +
              source + '\nconst helper=module.exports;const container=document.createElement("div");' +
              'helper.init({container,tool:["snippets"]});helper.hide();return helper;})()';
            const reply = await agent.sendCommand('Runtime.evaluate', {
              expression, objectGroup: 'electromux-snippets'
            });
            if (reply.exceptionDetails || !reply.result.objectId) throw new Error('Could not initialize target snippets');
            return reply.result.objectId;
          })().catch(error => { snippetHelper = undefined; throw error; });
        }
        const reply = await agent.sendCommand('Runtime.callFunctionOn', {
          objectId: await snippetHelper,
          functionDeclaration: 'function(name){this.get("snippets").run(name);}',
          arguments: [{ value: name }], userGesture: true
        });
        if (reply.exceptionDetails) throw new Error(reply.exceptionDetails.exception?.description ?? reply.exceptionDetails.text);
      };
      ipcMain.handle(channel, (event, action, params) => {
        if (event.sender !== ui || event.senderFrame !== ui.mainFrame || event.senderFrame.url !== url) throw new Error('Unexpected inspector sender');
        if (['Runtime.evaluate', 'Runtime.callFunctionOn', 'DOM.getDocument', 'Page.getResourceTree', 'Page.getResourceContent', 'Network.getResponseBody', 'CSS.getComputedStyleForNode', 'CSS.getMatchedStylesForNode', 'DOM.getBoxModel', 'DOM.getOuterHTML', 'DOM.resolveNode', 'DOMDebugger.getEventListeners', 'Runtime.releaseObjectGroup', 'DOM.setInspectedNode', 'DOM.removeNode', 'DOM.pushNodesByBackendIdsToFrontend', 'Overlay.highlightNode', 'Overlay.hideHighlight', 'Overlay.setInspectMode'].includes(action)) return agent.sendCommand(action, params);
        if (action === 'runSnippet') {
          if (!['Border All', 'Refresh Page', 'Search Text', 'Edit Page', 'Fit Screen'].includes(params?.name))
            return plugins.load(params?.name);
          return runSnippet(params.name);
        }
        if (action === 'selectPlugin') return plugins.select(params.name);
        if (action === 'pluginBounds') {
          plugins.setRect(params);
          layout();
          return;
        }
        if (action === 'header') return headerState();
        if (action === 'close') { close(); return; }
        if (action === 'pin') floating?.setAlwaysOnTop(!floating.isAlwaysOnTop());
        else if (action === 'minimize' && floating) floating.minimize();
        else if (action === 'collapse' || action === 'minimize') {
          collapsed = !collapsed;
          if (floating) {
            floating.setResizable(!collapsed);
            (floating as Electron.BrowserWindow & { _setCollapsedHeaderHeight(height: number): void })._setCollapsedHeaderHeight(collapsed ? headerHeight : 0);
          }
        }
        else if (action === 'detach') {
          if (floating && !owner) return;
          const old = floating;
          floating = old ? null : createWindow();
          const next = floating ?? owner!;
          state.parent.removeListener('resize', layout);
          state.parent.contentView.removeChildView(view);
          state.parent = next;
          next.contentView.addChildView(view);
          next.on('resize', layout);
          floating?.once('closed', close);
          old?.removeListener('closed', close);
          old?.destroy();
          collapsed = false;
          next.show();
        } else throw new Error('Unknown inspector action');
        layout();
        publishHeader();
      });
      void ui.loadURL(url).then(async () => {
        if (closed) return;
        agent.on('message', message);
        await agent.sendCommand('DOM.enable');
        await Promise.all(['CSS', 'Overlay', 'Runtime', 'Network', 'Page'].map(domain => agent.sendCommand(domain + '.enable')));
        if (!closed) {
          floating?.show();
          target.emit('devtools-opened');
        }
      }).catch(error => { console.error('Failed to open Eruda:', error); close(); });
    } catch (error) { close(); throw error; }
  };
}

function getWebFrame(contents: Electron.WebContents, frame: number | [number, number]) {
  let webFrame: Electron.WebFrameMain | undefined;
  if (typeof frame === 'number') {
    webFrame = webFrameMain.fromId(contents.mainFrame.processId, frame);
  } else if (Array.isArray(frame) && frame.length === 2 && frame.every((value) => typeof value === 'number')) {
    webFrame = webFrameMain.fromId(frame[0], frame[1]);
  } else {
    throw new Error('Missing required frame argument (must be number or [processId, frameId])');
  }
  // Frame ids are global; only address frames that belong to |contents|.
  if (webFrame && webFrame.top !== contents.mainFrame) return undefined;
  return webFrame;
}

WebContents.prototype.sendToFrame = function (frameId, channel, ...args) {
  const frame = getWebFrame(this, frameId);
  if (!frame) return false;
  frame.send(channel, ...args);
  return true;
};

const waitTillCanExecuteJavaScript = async (webContents: Electron.WebContents) => {
  if (webContents.getURL() && !webContents.isLoadingMainFrame()) return;

  return new Promise<void>((resolve) => {
    webContents.once('did-stop-loading', () => {
      resolve();
    });
  });
};

// Make sure WebContents::executeJavaScript would run the code only when the
// WebContents has been loaded.
WebContents.prototype.executeJavaScript = async function (code, hasUserGesture) {
  await waitTillCanExecuteJavaScript(this);
  return this._executeJavaScript(0, [{ code: String(code) }], !!hasUserGesture);
};
WebContents.prototype.executeJavaScriptInIsolatedWorld = async function (worldId, code, hasUserGesture) {
  if (!Number.isInteger(worldId)) throw new TypeError('worldId must be an integer');
  await waitTillCanExecuteJavaScript(this);
  return this._executeJavaScript(worldId, code, !!hasUserGesture);
};

WebContents.prototype.loadFile = loadFile;

WebContents.prototype.copyVideoFrameAt = function (x: number, y: number) {
  this.mainFrame.copyVideoFrameAt(x, y);
};

WebContents.prototype.saveVideoFrameAs = function (x: number, y: number) {
  this.mainFrame.saveVideoFrameAs(x, y);
};

WebContents.prototype.setWindowOpenHandler = function (
  handler: (details: Electron.HandlerDetails) => Electron.WindowOpenHandlerResponse
) {
  this._windowOpenHandler = handler;
};

WebContents.prototype._callWindowOpenHandler = function (
  event: Electron.Event,
  details: Electron.HandlerDetails
): {
  browserWindowConstructorOptions: BrowserWindowConstructorOptions | null;
  outlivesOpener: boolean;
  createWindow?: Electron.CreateWindowFunction;
} {
  const defaultResponse = {
    browserWindowConstructorOptions: null,
    outlivesOpener: false,
    createWindow: undefined
  };
  if (!this._windowOpenHandler) {
    return defaultResponse;
  }

  const response = this._windowOpenHandler(details);

  if (typeof response !== 'object') {
    event.preventDefault();
    console.error(`The window open handler response must be an object, but was instead of type '${typeof response}'.`);
    return defaultResponse;
  }

  if (response === null) {
    event.preventDefault();
    console.error('The window open handler response must be an object, but was instead null.');
    return defaultResponse;
  }

  if (response.action === 'deny') {
    event.preventDefault();
    return defaultResponse;
  } else if (response.action === 'allow') {
    return {
      browserWindowConstructorOptions:
        typeof response.overrideBrowserWindowOptions === 'object' ? response.overrideBrowserWindowOptions : null,
      outlivesOpener: typeof response.outlivesOpener === 'boolean' ? response.outlivesOpener : false,
      createWindow: typeof response.createWindow === 'function' ? response.createWindow : undefined
    };
  } else {
    event.preventDefault();
    console.error("The window open handler response must be an object with an 'action' property of 'allow' or 'deny'.");
    return defaultResponse;
  }
};

// Deprecation warnings for navigation related APIs.
const canGoBackDeprecated = deprecate.warnOnce('webContents.canGoBack', 'webContents.navigationHistory.canGoBack');
WebContents.prototype.canGoBack = function () {
  canGoBackDeprecated();
  return this._canGoBack();
};

const canGoForwardDeprecated = deprecate.warnOnce(
  'webContents.canGoForward',
  'webContents.navigationHistory.canGoForward'
);
WebContents.prototype.canGoForward = function () {
  canGoForwardDeprecated();
  return this._canGoForward();
};

const canGoToOffsetDeprecated = deprecate.warnOnce(
  'webContents.canGoToOffset',
  'webContents.navigationHistory.canGoToOffset'
);
WebContents.prototype.canGoToOffset = function (index: number) {
  canGoToOffsetDeprecated();
  return this._canGoToOffset(index);
};

const clearHistoryDeprecated = deprecate.warnOnce('webContents.clearHistory', 'webContents.navigationHistory.clear');
WebContents.prototype.clearHistory = function () {
  clearHistoryDeprecated();
  return this._clearHistory();
};

const goBackDeprecated = deprecate.warnOnce('webContents.goBack', 'webContents.navigationHistory.goBack');
WebContents.prototype.goBack = function () {
  goBackDeprecated();
  return this._goBack();
};

const goForwardDeprecated = deprecate.warnOnce('webContents.goForward', 'webContents.navigationHistory.goForward');
WebContents.prototype.goForward = function () {
  goForwardDeprecated();
  return this._goForward();
};

const goToIndexDeprecated = deprecate.warnOnce('webContents.goToIndex', 'webContents.navigationHistory.goToIndex');
WebContents.prototype.goToIndex = function (index: number) {
  goToIndexDeprecated();
  return this._goToIndex(index);
};

const goToOffsetDeprecated = deprecate.warnOnce('webContents.goToOffset', 'webContents.navigationHistory.goToOffset');
WebContents.prototype.goToOffset = function (index: number) {
  goToOffsetDeprecated();
  return this._goToOffset(index);
};

const consoleMessageDeprecated = deprecate.warnOnceMessage(
  "'console-message' arguments are deprecated and will be removed. Please use Event<WebContentsConsoleMessageEventParams> object instead."
);

// Add JavaScript wrappers for WebContents class.
WebContents.prototype._init = function () {
  this._windowOpenHandler = null;

  const ipc = new IpcMainImpl();
  Object.defineProperty(this, 'ipc', {
    get() {
      return ipc;
    },
    enumerable: true
  });

  initializeNavigationHistory.call(this);

  if (this.getType() !== 'remote') {
    let windowOpenOverriddenOptions: BrowserWindowConstructorOptions | null = null;
    let windowOpenOutlivesOpenerOption: boolean = false;
    let createWindow: Electron.CreateWindowFunction | undefined;

    this.on('-will-add-new-contents', (event, url, frameName, rawFeatures, disposition, referrer, postData) => {
      const postBody = postData
        ? {
            data: postData,
            ...parseContentTypeFormat(postData)
          }
        : undefined;
      const details: Electron.HandlerDetails = {
        url,
        frameName,
        features: rawFeatures,
        disposition,
        referrer,
        postBody
      };

      let result: ReturnType<typeof this._callWindowOpenHandler>;
      try {
        result = this._callWindowOpenHandler(event, details);
      } catch (err) {
        event.preventDefault();
        throw err;
      }

      windowOpenOutlivesOpenerOption = result.outlivesOpener;
      windowOpenOverriddenOptions = result.browserWindowConstructorOptions;
      createWindow = result.createWindow;
      if (!event.defaultPrevented) {
        const secureOverrideWebPreferences = windowOpenOverriddenOptions
          ? {
              // Allow setting of backgroundColor as a webPreference even though
              // it's technically a BrowserWindowConstructorOptions option because
              // we need to access it in the renderer at init time.
              backgroundColor: windowOpenOverriddenOptions.backgroundColor,
              transparent: windowOpenOverriddenOptions.transparent,
              ...windowOpenOverriddenOptions.webPreferences
            }
          : undefined;
        const { webPreferences: parsedWebPreferences } = parseFeatures(rawFeatures);
        const webPreferences = makeWebPreferences({
          embedder: this,
          insecureParsedWebPreferences: parsedWebPreferences,
          secureOverrideWebPreferences
        });
        windowOpenOverriddenOptions = {
          ...windowOpenOverriddenOptions,
          webPreferences
        };
        this._setNextChildWebPreferences(webPreferences);
      }
    });

    // Create a new browser window for window.open() and for links opened into
    // a new window; both arrive here with the new webContents already created.
    this.on(
      '-add-new-contents',
      (
        event,
        webContents,
        disposition,
        _userGesture,
        _left,
        _top,
        _width,
        _height,
        url,
        frameName,
        referrer,
        rawFeatures,
        postData
      ) => {
        const overriddenOptions = windowOpenOverriddenOptions || undefined;
        const outlivesOpener = windowOpenOutlivesOpenerOption;
        const windowOpenFunction = createWindow;

        createWindow = undefined;
        windowOpenOverriddenOptions = null;
        // false is the default
        windowOpenOutlivesOpenerOption = false;

        if (
          disposition !== 'foreground-tab' &&
          disposition !== 'new-window' &&
          disposition !== 'background-tab' &&
          disposition !== 'save-to-disk'
        ) {
          event.preventDefault();
          return;
        }

        openGuestWindow({
          embedder: this,
          guest: webContents,
          overrideBrowserWindowOptions: overriddenOptions,
          disposition,
          referrer,
          postData,
          windowOpenArgs: {
            url,
            frameName,
            features: rawFeatures
          },
          outlivesOpener,
          createWindow: windowOpenFunction
        });
      }
    );
  }

  const originCounts = new Map<string, number>();
  const openDialogs = new Set<AbortController>();
  this.on('-run-dialog', async (info, callback) => {
    const origin = info.frame.origin === 'file://' ? info.frame.url : info.frame.origin;
    if ((originCounts.get(origin) ?? 0) < 0) return callback(false, '');

    const prefs = this.getLastWebPreferences();
    if (!prefs || prefs.disableDialogs) return callback(false, '');

    // We don't support prompt() for some reason :)
    if (info.dialogType === 'prompt') return callback(false, '');

    originCounts.set(origin, (originCounts.get(origin) ?? 0) + 1);

    // TODO: translate?
    const checkbox =
      originCounts.get(origin)! > 1 && prefs.safeDialogs
        ? prefs.safeDialogsMessage || 'Prevent this app from creating additional dialogs'
        : '';
    const parent = this.getOwnerBrowserWindow();
    const abortController = new AbortController();
    const options: MessageBoxOptions = {
      message: info.messageText,
      checkboxLabel: checkbox,
      signal: abortController.signal,
      ...(info.dialogType === 'confirm'
        ? {
            buttons: ['OK', 'Cancel'],
            defaultId: 0,
            cancelId: 1
          }
        : {
            buttons: ['OK'],
            defaultId: -1, // No default button
            cancelId: 0
          })
    };
    openDialogs.add(abortController);
    const promise =
      parent && !prefs.offscreen ? dialog.showMessageBox(parent, options) : dialog.showMessageBox(options);
    try {
      const result = await promise;
      if (abortController.signal.aborted || this.isDestroyed()) return;
      if (result.checkboxChecked) originCounts.set(origin, -1);
      return callback(result.response === 0, '');
    } finally {
      openDialogs.delete(abortController);
    }
  });

  this.on('-cancel-dialogs', () => {
    for (const controller of openDialogs) {
      controller.abort();
    }
    openDialogs.clear();
  });

  (this as NodeJS.EventEmitter).on('newListener', (eventName: string | symbol, listener: (...args: any[]) => void) => {
    if (process.platform === 'android' && eventName === 'context-menu' && !this.isDestroyed()) {
      this._setAndroidContextMenuObserved(true);
    }
    if (eventName === 'console-message') {
      // TODO(samuelmaddock): remove deprecated 'console-message' arguments
      if (listener.length > 1) consoleMessageDeprecated();
      if (!this.isDestroyed()) this._setConsoleMessageObserved(true);
    }
  });
  this.on('removeListener' as any, (eventName: string | symbol) => {
    if (process.platform === 'android' && eventName === 'context-menu' && !this.isDestroyed() && this.listenerCount('context-menu') === 0) {
      this._setAndroidContextMenuObserved(false);
    }
    if (eventName === 'console-message' && !this.isDestroyed() && this.listenerCount('console-message') === 0) {
      this._setConsoleMessageObserved(false);
    }
  });
};

// Public APIs.
export function create(options = {}): Electron.WebContents {
  return new (WebContents as any)(options);
}

export function fromId(id: number) {
  return binding.fromId(id);
}

export function fromFrame(frame: Electron.WebFrameMain) {
  return binding.fromFrame(frame);
}

export function fromDevToolsTargetId(targetId: string) {
  return binding.fromDevToolsTargetId(targetId);
}

export function getFocusedWebContents() {
  let focused = null;
  for (const contents of binding.getAllWebContents()) {
    if (!contents.isFocused()) continue;
    if (focused == null) focused = contents;
    // Return webview web contents which may be embedded inside another
    // web contents that is also reporting as focused
    if (contents.getType() === 'webview') return contents;
  }
  return focused;
}
export function getAllWebContents() {
  return binding.getAllWebContents();
}
