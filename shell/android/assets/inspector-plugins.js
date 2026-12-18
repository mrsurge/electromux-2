// Each external tool has a tab in the persistent Eruda instance. Its contents
// are the actual target-owned guest View. No plug-in script runs in this page.
function connectInspectorPlugins(bridge, snippets) {
  const tabs = new Set();
  let active;
  let panel;
  const update = () => {
    const rect = panel?.getBoundingClientRect();
    const width = document.documentElement.clientWidth;
    void bridge.call("pluginBounds", rect && width && rect.height > 0 ?
      {y:rect.top / width, height:rect.height / width} : undefined).catch(report);
  };
  function report(error) { eruda.get().notify(String(error)); }
  const observer = new ResizeObserver(update);
  function clearPanel() {
    if (panel) observer.unobserve(panel);
    panel = undefined;
    active = undefined;
    update();
  }
  function present(name) {
    if (!tabs.has(name)) {
      tabs.add(name);
      let node;
      eruda.add({
        name,
        init(el) { node = el.get(0); },
        show() {
          node.style.display = "block";
          active = name;
          panel = node;
          observer.observe(node);
          void bridge.call("selectPlugin", {name}).then(update).catch(report);
        },
        hide() {
          node.style.display = "none";
          if (active === name) clearPanel();
        },
        destroy() { node.remove(); if (active === name) clearPanel(); }
      });
    }
    eruda.show(name);
  }
  for (const snippet of snippets._snippets) {
    snippet.fn = () => bridge.call("runSnippet", {name: snippet.name})
      .then(name => { if (typeof name === "string") present(name); })
      .catch(report);
  }
  window.addEventListener("resize", update);
  return () => {
    if (active) eruda.show("snippets");
    for (const name of tabs) eruda.remove(name);
    tabs.clear();
  };
}
