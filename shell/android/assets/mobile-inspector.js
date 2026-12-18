const bridge = window.inspector;
const tools = document.getElementById("tools");
// Stock Eruda obtains Network events through its Chobitsu domain. Route that
// domain to the inspected WebContents before the stock tool subscribes.
const networkListeners = new Map();
const responseBodies = new Map();
const localDomain = eruda.chobitsu.domain.bind(eruda.chobitsu);
let targetInfo;
const remoteNetwork = {
  enable() {},
  getCookies() { return {cookies: []}; },
  on(method, listener) {
    if (!networkListeners.has(method)) networkListeners.set(method, new Set());
    networkListeners.get(method).add(listener);
  },
  off(method, listener) { networkListeners.get(method)?.delete(listener); },
  getResponseBody({requestId}) { return {body: responseBodies.get(requestId) ?? ""}; },
};
const overlayListeners = new Set();
const remoteOverlay = {
  enable() {}, disable() {},
  on(method, fn) { if (method === "inspectNodeRequested") overlayListeners.add(fn); },
  off(method, fn) { overlayListeners.delete(fn); },
  hideHighlight() { void bridge.call("Overlay.hideHighlight").catch(() => {}); },
};
eruda.chobitsu.domain = name => {
  if (name === "Network") return remoteNetwork;
  if (name === "DOM" || name === "Overlay") return remoteOverlay;
  return localDomain(name);
};

async function networkEvent(method, data) {
  const listeners = networkListeners.get(method);
  if (method === "responseReceived" && data.response.headers) {
    const headers = Object.fromEntries(Object.entries(data.response.headers).map(([k,v])=>[k.toLowerCase(),v]));
    data = {...data,response:{...data.response,headers}};
  }
  if (!listeners?.size) return;
  if (method === "loadingFinished") {
    // Upstream reads the body synchronously during this notification. Retain
    // it only until the stock request model has consumed the event.
    try {
      const response = await bridge.call("Network.getResponseBody", {requestId: data.requestId});
      responseBodies.set(data.requestId, response.body);
    } catch {
      // Redirects, evicted bodies and some cached responses have no CDP body.
    }
  }
  try {
    for (const listener of listeners) listener(data);
  } finally {
    responseBodies.delete(data.requestId);
  }
}
eruda.init({ container: tools, inline: true, tool: ["console", "elements", "network", "resources", "sources", "info", "snippets"] });
const resetPlugins = connectInspectorPlugins(bridge, eruda.get("snippets"));
const refreshElements = connectInspectorElements(bridge, eruda.get("elements"), remoteOverlay);
const refreshResources = connectInspectorResources(bridge, eruda.get("resources"), remoteNetwork);
const sources = eruda.get("sources");
// Keep document previews unprivileged even when their URL is supplied by the
// inspected app. Renderer-provided URLs never navigate the inspector itself.
sources._renderIframe = function() {
  let url;
  try { url = new URL(this._data.val); } catch { return; }
  if (!["http:","https:"].includes(url.protocol)) return this.set("raw",url.href);
  const frame = document.createElement("iframe");
  frame.sandbox = "allow-scripts allow-forms";
  frame.src = url.href;
  this._$el.get(0).replaceChildren(frame);
};
let sourceRequest = 0;
sources._renderDef = async function () {
  const request = ++sourceRequest;
  try {
    const {frameTree} = await bridge.call("Page.getResourceTree");
    const {content} = await bridge.call("Page.getResourceContent", {
      frameId: frameTree.frame.id, url: frameTree.frame.url
    });
    if (request === sourceRequest && this.active) this.set("html", content);
  } catch (error) {
    if (request === sourceRequest && this.active) this.set("raw", String(error));
  }
};

async function refreshInfo() {
  const response = await bridge.call("Runtime.evaluate", {
    expression: "({url:location.href, ua:navigator.userAgent, screen:[screen.width,screen.height], viewport:[innerWidth,innerHeight], dpr:devicePixelRatio})",
    returnByValue: true
  });
  const data = response.result.value;
  if (!data) return;
  targetInfo = data;
  // Stock Info accepts HTML values. Escape all inspected-page strings.
  const escape = value => {
    const span = document.createElement("span");
    span.textContent = String(value);
    return span.innerHTML;
  };
  const info = eruda.get("info");
  info.add("Location", escape(data.url));
  info.add("User Agent", escape(data.ua));
  info.add("Device", "<table><tbody>" + [
    ["screen", data.screen.join(" × ")], ["viewport", data.viewport.join(" × ")], ["pixel ratio", data.dpr]
  ].map(([key, value]) => "<tr><td>" + key + "</td><td>" + escape(value) + "</td></tr>").join("") + "</tbody></table>");
}
eruda.get().on("showTool", name => {
  if (name === "info") void refreshInfo().catch(error => eruda.get().notify(String(error)));
});
const network = eruda.get("network");
network._$control.get(0).addEventListener("click",event => {
  if (!event.target.closest(".eruda-copy-curl") || !network._selectedRequest || !targetInfo) return;
  event.stopImmediatePropagation();
  const request = network._selectedRequest;
  const original = request.reqHeaders;
  const copy = Object.assign(Object.create(null),original);
  for (const [name,value] of [["Referer",targetInfo.url],["User-Agent",targetInfo.ua]]) {
    Object.defineProperty(copy,name,{enumerable:true,get:()=>value,set(){}});
  }
  request.reqHeaders = copy;
  try { network._copyCurl(); } finally { request.reqHeaders = original; }
},true);
const consoleTool = eruda.get("console");
const logger = consoleTool._logger;
// Luna owns rendering, filtering, grouping, selection and copy. Only its
// execution target changes. Keep the target's own console untouched.
consoleTool.restoreConsole();
consoleTool.ignoreGlobalErr();
const rememberObject = connectInspectorObjects(bridge, logger);

async function remoteValue(object, table = false) {
  if ("value" in object) return object.value;
  if (object.unserializableValue === "NaN") return NaN;
  if (object.unserializableValue === "Infinity") return Infinity;
  if (object.unserializableValue === "-Infinity") return -Infinity;
  if (object.unserializableValue === "-0") return -0;
  if (object.type === "bigint") return BigInt(object.unserializableValue.slice(0, -1));
  if (object.type === "undefined") return undefined;
  if (object.subtype === "error") {
    const error = new Error(object.description?.split("\n")[0] ?? "Error");
    error.stack = object.description;
    return error;
  }
  if (object.objectId && object.type === "object") {
    if (table) {
      const reply = await bridge.call("Runtime.callFunctionOn", {
        objectId: object.objectId, functionDeclaration:"function(){return this}", returnByValue:true
      }).catch(() => null);
      if (reply?.result && "value" in reply.result) return rememberObject(reply.result.value,object.objectId);
    }
    // Build an inert preview from CDP metadata. Getting an object into the
    // console must not execute its getters or toJSON in the inspected page.
    const preview = object.subtype === "array" ? [] : {};
    for (const entry of object.preview?.properties ?? []) {
      if (Array.isArray(preview) && entry.name === "length") continue;
      let value = entry.value;
      if (entry.type === "number") value = Number(value);
      else if (entry.type === "boolean") value = value === "true";
      else if (entry.type === "undefined") value = undefined;
      Object.defineProperty(preview,entry.name,{value,enumerable:true,configurable:true,writable:true});
    }
    return rememberObject(preview,object.objectId);
  }
  return object.description ?? object.unserializableValue ?? object.type;
}
logger.evaluate = async expression => {
  logger.insert({type: "input", args: [expression], ignoreFilter: true});
  try {
    const reply = await bridge.call("Runtime.evaluate", {
      expression, awaitPromise: true, generatePreview: true, includeCommandLineAPI: true, objectGroup: "electromux-console"
    });
    if (reply.exceptionDetails) throw new Error(reply.exceptionDetails.exception?.description ?? reply.exceptionDetails.text);
    logger.output(await remoteValue(reply.result));
  } catch (error) { logger.insert({type: "error", args: [error], ignoreFilter: true}); }
};
const levels = {
  log: "log", debug: "debug", info: "info", warning: "warn", error: "error", dir: "dir",
  table: "table", trace: "trace", startGroup: "group", startGroupCollapsed: "groupCollapsed", endGroup: "groupEnd",
  clear: "clear", assert: "error"
};
let consoleEvents = Promise.resolve();
bridge.listen((method, data) => {
  if (method === "Electromux.header") updateHeader(data);
  if (method === "Electromux.documentChanged") { resetPlugins(); refreshElements(method,data); }
  if (method === "DOM.childNodeInserted" && eruda.get("resources").active && eruda.get("resources").config.get("observeElement")) {
    if (["LINK","IMG","SCRIPT","IFRAME"].includes(data.node?.nodeName)) refreshResources();
  }
  if (method === "Runtime.consoleAPICalled" && consoleTool.config.get("overrideConsole")) {
    consoleEvents = consoleEvents.then(async () => {
      const level = levels[data.type] ?? "log";
      const args = await Promise.all(data.args.map(arg => remoteValue(arg, data.type === "table")));
      (typeof consoleTool[level] === "function" ? consoleTool[level] : consoleTool.log)(...args);
    }).catch(error => logger.error(error));
  }
  if (method === "Runtime.exceptionThrown" && consoleTool.config.get("catchGlobalErr")) consoleTool.error(data.exceptionDetails.exception?.description ?? data.exceptionDetails.text);
  if (method === "Overlay.inspectNodeRequested") for (const listener of overlayListeners) listener(data);
  if (method.startsWith("DOM.")) refreshElements(method,data);
  if (method.startsWith("Network.")) void networkEvent(method.slice("Network.".length), data);
  if (method === "Page.frameNavigated" && !data.frame.parentId) {
    ++sourceRequest;
    if (eruda.get("resources").active) refreshResources();
    consoleTool.info("Navigated to " + data.frame.url);
    void refreshInfo().catch(error => eruda.get().notify(String(error)));
  }
});
const header = document.querySelector("header");
for (const type of ["pointerover", "pointerdown"])
  header.addEventListener(type, event => header.classList.toggle("mouse", event.pointerType === "mouse"));
header.addEventListener("pointerleave", () => header.classList.remove("mouse"));
window.addEventListener("blur", () => header.classList.remove("mouse"));
function updateHeader({floating, collapsed, pinned, canDock}) {
  document.querySelector("header").classList.toggle("floating", floating);
  document.getElementById("minimize").hidden = !floating;
  document.getElementById("pin").hidden = !floating;
  document.getElementById("pin").setAttribute("aria-pressed", String(pinned));
  const collapse = document.getElementById("collapse");
  collapse.setAttribute("aria-expanded", String(!collapsed));
  collapse.title = collapsed ? "Expand" : "Collapse";
  collapse.setAttribute("aria-label", collapse.title);
  const detach = document.getElementById("detach");
  detach.hidden = floating && !canDock;
  detach.title = floating ? "Dock" : "Detach";
  detach.setAttribute("aria-label", detach.title);
}
for (const action of ["collapse","minimize","detach","pin","close"])
  document.getElementById(action).onclick = () => void bridge.call(action);
void bridge.call("header").then(updateHeader);
eruda.show("console");
eruda.show();
