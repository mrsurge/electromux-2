// Adapt the stock Resources tool's data sources to the selected WebContents.
// The inspector retains the original grids, selection, filtering, clipboard,
// source previews, and settings. Target strings enter the UI as text.
function connectInspectorResources(bridge, resources, networkDomain) {
  let snapshot = {localStorage: [], sessionStorage: [], cookies: [], assets: []};
  let revision = 0;
  const contentCache = new Map();
  async function resourceContent(url) {
    if (contentCache.has(url)) return contentCache.get(url);
    const request = (async () => {
      const {frameTree} = await bridge.call("Page.getResourceTree");
      function findFrame(frame) {
        if (frame.frame.url === url || frame.resources?.some(r => r.url === url)) return frame;
        for (const child of frame.childFrames ?? []) {
          const match = findFrame(child);
          if (match) return match;
        }
      }
      const frame = findFrame(frameTree) ?? frameTree;
      const resource = frame.resources?.find(r => r.url === url);
      const response = await bridge.call("Page.getResourceContent",{frameId:frame.frame.id,url});
      return {...response,mimeType:resource?.mimeType ?? frame.frame.mimeType};
    })();
    contentCache.set(url,request);
    try { return await request; }
    catch(error) { if (contentCache.get(url) === request) contentCache.delete(url); throw error; }
  }
  const imageURL = async url => {
    if (url.startsWith("data:image/")) return url;
    const {content,base64Encoded,mimeType} = await resourceContent(url);
    if (!mimeType?.startsWith("image/")) throw new Error("Image contents are unavailable");
    return "data:" + mimeType + (base64Encoded ? ";base64," + content : "," + encodeURIComponent(content));
  };
  const images = new IntersectionObserver(entries => {
    for (const entry of entries) if (entry.isIntersecting) {
      const image = entry.target;
      images.unobserve(image);
      void imageURL(image.dataset.targetUrl).then(src => { image.src = src; }).catch(() => {});
    }
  });

  const originalRefresh = resources.refresh.bind(resources);
  const sections = [
    ["Script", "_$script", "script", "js"],
    ["Stylesheet", "_$stylesheet", "stylesheet", "css"],
    ["Iframe", "_$iframe", "iframe", "iframe"],
    ["Image", "_$image", "image", "img"],
  ];

  async function evaluate(expression) {
    const result = await bridge.call("Runtime.evaluate", {expression, returnByValue: true});
    if (result.exceptionDetails) throw new Error(result.exceptionDetails.text);
    return result.result.value;
  }
  function report(error) { eruda.get().notify(String(error)); }
  function collect() {
    function entries(name) {
      try { return Object.entries(window[name]); } catch { return []; }
    }
    return {
      localStorage: entries("localStorage"),
      sessionStorage: entries("sessionStorage"),
      cookies: document.cookie.split(/;\s*/).filter(Boolean).map(cookie => {
        const i = cookie.indexOf("=");
        return {name: cookie.slice(0, i), value: cookie.slice(i + 1)};
      }),
      scripts: [...new Set(Array.from(document.scripts, el => el.src).filter(Boolean))],
      styles: [...new Set(Array.from(document.querySelectorAll('link[rel="stylesheet"]'), el => el.href))],
      frames: [...new Set(Array.from(document.querySelectorAll("iframe[src]"), el => el.src))],
      images: [...new Set([...Array.from(document.images, el => el.currentSrc || el.src),
        ...performance.getEntriesByType("resource").filter(r => r.initiatorType === "img").map(r => r.name)].filter(Boolean))].sort(),
    };
  }
  async function refresh() {
    const ticket = ++revision;
    const state = await evaluate("(" + collect.toString() + ")()");
    if (ticket !== revision || !state) return;
    snapshot = state;
    images.disconnect();
    originalRefresh();
  }
  const reload = () => { void refresh().catch(report); };
  resources.refresh = function () { reload(); return this; };
  resources._enableObserver = reload;
  resources._disableObserver = () => {};

  for (const [property, store] of [["_localStorage", "localStorage"], ["_sessionStorage", "sessionStorage"]]) {
    const grid = resources[property];
    grid._getVal = key => new Map(snapshot[store]).get(key);
    grid._refreshStorage = () => {
      grid._storeData = snapshot[store].filter(([key]) =>
        !resources.config.get("hideErudaSetting") || !(key.startsWith("eruda") || key === "active-eruda")
      ).map(([key, value]) => ({key, val: value.length > 200 ? value.slice(0, 197) + "..." : value}));
    };
    grid._$container.get(0).addEventListener("click", event => {
      const control = event.target.closest(".eruda-refresh-storage,.eruda-delete-storage,.eruda-clear-storage");
      if (!control) return;
      event.stopImmediatePropagation();
      if (control.matches(".eruda-refresh-storage")) return reload();
      const keys = control.matches(".eruda-clear-storage") ? grid._storeData.map(row => row.key) : [grid._selectedItem];
      if (keys.some(key => typeof key !== "string")) return;
      void evaluate(JSON.stringify(keys) + ".forEach(k=>" + store + ".removeItem(k))").then(refresh).catch(report);
    }, true);
  }
  networkDomain.getCookies = () => ({cookies: snapshot.cookies});
  const cookie = resources._cookie;
  cookie._$container.get(0).addEventListener("click", event => {
    const control = event.target.closest(".eruda-refresh-cookie,.eruda-delete-cookie,.eruda-clear-cookie");
    if (!control) return;
    event.stopImmediatePropagation();
    if (control.matches(".eruda-refresh-cookie")) return reload();
    // Resolve only cookies visible to target page JavaScript. Scope deletion
    // to its current origin and paths, as with an in-page Eruda instance.
    const names = control.matches(".eruda-clear-cookie") ? snapshot.cookies.map(c => c.name) : [cookie._selectedItem];
    if (names.some(name => typeof name !== "string")) return;
    const expire = names => {
      const paths = location.pathname.split("/");
      for (const name of names) {
        document.cookie = name + "=; Max-Age=0";
        for (let i = 1; i <= paths.length; ++i) {
          document.cookie = name + "=; Max-Age=0; Path=" + (paths.slice(0, i).join("/") || "/");
        }
      }
    };
    void evaluate("(" + expire.toString() + ")(" + JSON.stringify(names) + ")").then(refresh).catch(report);
  }, true);
  for (const [i, [title, slot, part, type]] of sections.entries()) {
    resources["refresh" + title] = function () {
      const host = this[slot].get(0);
      const heading = document.createElement("h2");
      heading.className = "eruda-title";
      heading.textContent = title;
      const refreshButton = document.createElement("div");
      refreshButton.className = "eruda-btn eruda-refresh-" + part;
      refreshButton.innerHTML = '<span class="eruda-icon-refresh"></span>';
      refreshButton.onclick = event => { event.stopPropagation(); reload(); };
      heading.append(refreshButton);
      const list = document.createElement("ul");
      list.className = type === "img" ? "eruda-image-list" : "eruda-link-list";
      const urls = snapshot[["scripts", "styles", "frames", "images"][i]] || [];
      const thresholds = {script:[5,10],stylesheet:[4,8],iframe:[0,0],image:[50,100]}[part];
      host.classList.remove("eruda-ok","eruda-warn","eruda-danger");
      if (urls.length) host.classList.add("eruda-" + (urls.length >= thresholds[1] ? "danger" : urls.length >= thresholds[0] ? "warn" : "ok"));
      if (!urls.length) list.append(Object.assign(document.createElement("li"), {textContent: "Empty"}));
      for (const url of urls) {
        const link = document.createElement("a");
        link.href = "#";
        link.textContent = url;
        if (type === "img") {
          const image = document.createElement("img");
          image.alt = url;
          image.className = "eruda-img-link";
          image.dataset.targetUrl = url;
          link.replaceChildren(image);
          images.observe(image);
        }
        link.onclick = async event => {
          event.preventDefault();
          try {
            const source = eruda.get("sources");
            if (type === "img") source.set("img",await imageURL(url));
            else if (type === "iframe") source.set("iframe",url);
            else source.set(type,(await resourceContent(url)).content);
            eruda.show("sources");
          } catch (error) { report(error); }
        };
        const row = document.createElement("li");
        if (type === "img") row.className = "eruda-image";
        row.append(link);
        list.append(row);
      }
      host.replaceChildren(heading, list);
      return this;
    };
  }
  return () => { contentCache.clear(); reload(); };
}
