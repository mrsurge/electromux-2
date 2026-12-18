// The stock Elements view requires Node objects. Its DOM viewer gets an inert
// document, with CDP backend node IDs identifying the corresponding live nodes.
function connectInspectorElements(bridge, elements, overlayEvents) {
  const ids = new WeakMap();
  let nodes = new Map();
  let domIds = new Map();
  let generation = 0;
  let timer;
  const report = error => eruda.get().notify(String(error));
  const escape = value => String(value).replace(/[&<>"']/g, c => ({"&":"&amp;", "<":"&lt;", ">":"&gt;", '"':"&quot;", "'":"&#39;"})[c]);
  function mirror(data, doc, index, byId) {
    let node;
    if (data.nodeType === Node.ELEMENT_NODE) {
      try { node = data.isSVG ? doc.createElementNS("http://www.w3.org/2000/svg",data.localName) : doc.createElement(data.localName || data.nodeName); }
      catch { node = doc.createElement("unknown"); }
      for (let i = 0; i < (data.attributes || []).length; i += 2) {
        // Eruda's breadcrumb formatter inserts attribute values into HTML.
        // Never introduce target-controlled markup in the inspector.
        try { node.setAttribute(data.attributes[i], escape(data.attributes[i + 1])); } catch {}
      }
    } else if (data.nodeType === Node.TEXT_NODE) node = doc.createTextNode(data.nodeValue);
    else if (data.nodeType === Node.COMMENT_NODE) node = doc.createComment(data.nodeValue);
    else return null;
    ids.set(node, data);
    index.set(data.backendNodeId, node);
    byId.set(data.nodeId,node);
    const shadow = data.shadowRoots?.find(root => root.shadowRootType !== "user-agent");
    if (shadow && node.attachShadow) {
      try {
        const root = node.attachShadow({mode:"open"});
        ids.set(root,shadow);
        index.set(shadow.backendNodeId,root);
        byId.set(shadow.nodeId,root);
        for (const child of shadow.children || []) {
          const mirrored = mirror(child,doc,index,byId);
          if (mirrored) root.append(mirrored);
        }
      } catch {}
    }
    for (const child of data.children || []) {
      const view = mirror(child, doc, index, byId);
      if (view) node.appendChild(view);
    }
    return node;
  }

  async function update() {
    const ticket = ++generation;
    const {root} = await bridge.call("DOM.getDocument", {depth: -1, pierce: true});
    if (ticket !== generation || !elements.active) return;
    const html = root.children.find(n => n.nodeType === Node.ELEMENT_NODE);
    if (!html) return;
    const doc = document.implementation.createHTMLDocument("");
    const index = new Map();
    const byId = new Map();
    const tree = mirror(html, doc, index, byId);
    doc.replaceChild(tree, doc.documentElement);
    const selected = ids.get(elements._curNode)?.backendNodeId;
    const expanded = [];
    function collect(viewer) {
      if (!viewer.isExpanded || viewer.options.isEndTag) return;
      const id = ids.get(viewer.options.node)?.backendNodeId;
      if (id) expanded.push(id);
      for (const child of viewer.childNodeDomViewers || []) collect(child);
    }
    collect(elements._domViewer);
    const Viewer = elements._domViewer.constructor;
    elements._domViewer.off("deselect", elements._back);
    elements._domViewer.off("select", elements._setNode);
    elements._domViewer.destroy();
    nodes = index;
    domIds = byId;
    elements._htmlEl = tree;
    elements._domViewer = new Viewer(elements._$domViewer.get(0), {node:tree});
    elements._domViewer.on("select", elements._setNode).on("deselect", elements._back);
    elements._domViewer.expand();
    // Restore branches lazily, in parent-first order.
    const wanted = new Set(expanded);
    function expand(viewer) {
      if (viewer.options.isEndTag) return;
      if (wanted.has(ids.get(viewer.options.node)?.backendNodeId)) viewer.expand();
      for (const child of viewer.childNodeDomViewers || []) expand(child);
    }
    expand(elements._domViewer);
    elements.select(nodes.get(selected) || doc.body || tree);
  }
  function schedule() {
    if (!elements.active || timer) return;
    timer = setTimeout(() => {timer = null; void update().catch(report);}, 30);
  }
  elements._$control.get(0).addEventListener("click", event => {
    const id = ids.get(elements._curNode);
    if (!id) return;
    if (event.target.closest(".eruda-copy-node")) {
      event.stopImmediatePropagation();
      void bridge.call("DOM.getOuterHTML", {backendNodeId:id.backendNodeId}).then(({outerHTML}) => {
        const field = document.createElement("textarea");
        field.value = outerHTML;
        document.body.append(field);
        field.select();
        const copied = document.execCommand("copy");
        field.remove();
        if (copied) eruda.get().notify("Copied");
      }).catch(report);
    }
    if (event.target.closest(".eruda-delete-node")) {
      event.stopImmediatePropagation();
      if (elements._curNode !== elements._htmlEl && elements._curNode.tagName !== "BODY")
        void bridge.call("DOM.pushNodesByBackendIdsToFrontend", {backendNodeIds:[id.backendNodeId]})
          .then(({nodeIds}) => nodeIds[0] && bridge.call("DOM.removeNode", {nodeId:nodeIds[0]}))
          .then(schedule).catch(report);
    }
  }, true);

  const detail = elements._detail;
  const originalRender = detail._render.bind(detail);
  let detailRevision = 0;
  detail._render = async () => {
    const id = ids.get(detail._curEl);
    if (!id) return;
    const revision = ++detailRevision;
    try {
      const [{computedStyle}, rules, box, eventListeners] = await Promise.all([
        bridge.call("CSS.getComputedStyleForNode", {nodeId:id.nodeId}),
        bridge.call("CSS.getMatchedStylesForNode", {nodeId:id.nodeId}),
        bridge.call("DOM.getBoxModel", {backendNodeId:id.backendNodeId}).catch(() => ({})),
        (async () => {
          const group = "electromux-element-" + revision;
          try {
            const {object} = await bridge.call("DOM.resolveNode", {backendNodeId:id.backendNodeId,objectGroup:group});
            return (await bridge.call("DOMDebugger.getEventListeners",{objectId:object.objectId,depth:1})).listeners;
          } finally { await bridge.call("Runtime.releaseObjectGroup",{objectGroup:group}); }
        })().catch(() => [])
      ]);
      if (revision !== detailRevision || ids.get(detail._curEl) !== id) return;
      const values = Object.fromEntries(computedStyle.map(p=>[p.name,p.value]));
      const entries = rule => Object.fromEntries((rule?.cssProperties || []).filter(p=>!p.disabled).map(p=>[p.name,escape(p.value)]));
      const styles = [{selectorText:"element.style",style:entries(rules.inlineStyle)},
        ...(rules.matchedCSSRules || []).map(({rule})=>({selectorText:rule.selectorList.text,style:entries(rule.style)}))];
      const interesting = new Set(["width","height","display", ...styles.flatMap(s=>Object.keys(s.style))]);
      const filter = (detail._computedStyleSearchKeyword || "").toLowerCase();
      const attrs = [];
      for (let i = 0; i < (id.attributes || []).length; i += 2)
        attrs.push({name:id.attributes[i], value:escape(id.attributes[i+1])});
      const listeners = Object.create(null);
      for (const entry of eventListeners) {
        (listeners[entry.type] ??= []).push({
          useCapture:entry.useCapture, listenerStr:entry.originalHandler?.description || entry.handler?.description || entry.type
        });
      }
      detail._getData = () => ({
        name:escape(id.nodeName.toLowerCase()), attributes:attrs, styles,
        listeners:eventListeners.length ? listeners : undefined,
        computedStyleSearchKeyword:filter, rmDefComputedStyle:detail._rmDefComputedStyle,
        computedStyle:Object.fromEntries(computedStyle.filter(p=>(!detail._rmDefComputedStyle || interesting.has(p.name)) &&
          (!filter || p.name.includes(filter) || p.value.toLowerCase().includes(filter))).map(p=>[p.name,escape(p.value)]))
      });
      if (box.model) {
        const sides = (prefix,suffix="")=>Object.fromEntries(["top","right","bottom","left"].map(side=>
          [side,escape(values[prefix+"-"+side+suffix] || "0px")]));
        detail._boxModel.getBoxModelData = () => ({
          margin:sides("margin"), padding:sides("padding"), border:sides("border","-width"),
          content:{width:escape(values.width),height:escape(values.height)}
        });
      }
      originalRender();
    } catch(error) { if (revision === detailRevision) report(error); }
  };
  function rgba(value) {
    const parts = value.match(/[\d.]+/g).map(Number);
    return {r:parts[0],g:parts[1],b:parts[2],a:parts[3] ?? 1};
  }
  function colors(config) {
    return Object.fromEntries(Object.entries(config || {}).map(([k,v])=>[k,k.endsWith("Color") && typeof v === "string" ? rgba(v) : v]));
  }
  overlayEvents.getNodeId = ({node}) => ({nodeId:ids.get(node)?.nodeId});
  // Eruda passes inspectNodeRequested.backendNodeId to this mirror lookup.
  overlayEvents.getNode = ({nodeId}) => ({node:nodes.get(nodeId)});
  overlayEvents.highlightNode = ({nodeId,highlightConfig}) => {
    if (nodeId) void bridge.call("Overlay.highlightNode",{nodeId,highlightConfig:colors(highlightConfig)}).catch(report);
  };
  let pickerColors;
  overlayEvents.setInspectMode = ({mode,highlightConfig}) => {
    const config = colors(highlightConfig);
    if (mode === "searchForNode") pickerColors = config;
    void bridge.call("Overlay.setInspectMode",{mode,highlightConfig:config}).catch(report);
  };
  // Stock Eruda finishes the pick and hides its transient highlight first.
  // Its wide detail pane repaints the selected box. Do the same for compact
  // inspectors without opening that pane or changing the inspected page.
  overlayEvents.on("inspectNodeRequested", ({backendNodeId}) => {
    if (!pickerColors || !elements.active || elements._splitMode) return;
    void bridge.call("Overlay.highlightNode", {
      backendNodeId, highlightConfig: {...pickerColors, showInfo:true}
    }).catch(report);
  });
  eruda.get().on("showTool",name=>{if(name==="elements") schedule();});
  elements.on("change", node => {
    const entry = ids.get(node);
    if (entry) void bridge.call("DOM.setInspectedNode",{nodeId:entry.nodeId}).catch(report);
  });
  return (method, data) => {
    if (method === "DOM.documentUpdated" || method === "Electromux.documentChanged") {
      ++generation;
      ++detailRevision;
      nodes.clear();
      domIds.clear();
      elements._htmlEl = document.implementation.createHTMLDocument("").documentElement;
      schedule();
      return;
    }
    if (!elements.active) return;
    const node = domIds.get(data.nodeId);
    if (method === "DOM.attributeModified" && node?.setAttribute) {
      try { node.setAttribute(data.name,escape(data.value)); } catch {}
      const record = ids.get(node);
      const attrs = record.attributes || (record.attributes = []);
      for (let i = 0; i < attrs.length; i += 2) {
        if (attrs[i] === data.name) { attrs[i+1] = data.value; return; }
      }
      attrs.push(data.name,data.value);
    } else if (method === "DOM.attributeRemoved" && node?.removeAttribute) {
      node.removeAttribute(data.name);
      const attrs = ids.get(node).attributes || [];
      for (let i = 0; i < attrs.length; i += 2) {
        if (attrs[i] === data.name) { attrs.splice(i,2); break; }
      }
    } else if (method === "DOM.characterDataModified" && node) {
      node.nodeValue = data.characterData;
    } else schedule();
  };
}
