// Use the same Licia serializer and Luna object renderer as upstream. The
// serializer runs against the original remote object, including cycles,
// descriptors and prototypes. Lazy expansion fetches it at click time.
function connectInspectorObjects(bridge, logger) {
  const handles = new WeakMap();
  const declaration = serializeErudaObject.toString();
  async function serialize(handle, options) {
    const result = await bridge.call("Runtime.callFunctionOn", {
      objectId: handle, functionDeclaration: declaration, arguments: [{value:options}], returnByValue:true
    });
    if (result.exceptionDetails) throw new Error(result.exceptionDetails.exception?.description ?? result.exceptionDetails.text);
    return JSON.parse(result.result.value);
  }
  // Obtain the stock Log prototype before any inspected-page events arrive.
  logger.insertSync("debug", [""]);
  const proto = Object.getPrototypeOf(logger.lastLog);
  logger.clear(true);
  const localExtract = proto.extractObj;
  proto.extractObj = function(obj, options, done) {
    const handle = handles.get(obj);
    if (!handle) return localExtract.call(this, obj, options, done);
    void serialize(handle, {accessGetter:this.accessGetter,unenumerable:this.unenumerable,symbol:this.unenumerable,
      timeout:1000,...options}).then(done).catch(() => localExtract.call(this,obj,options,done));
  };
  const localRender = proto.renderObjectViewer;
  proto.renderObjectViewer = async function(preview) {
    const id = preview.dataset.id;
    const obj = this.objects[id];
    const handle = handles.get(obj);
    if (!this.lazyEvaluation || !handle) return localRender.call(this,preview);
    const lazy = this.lazyEvaluation;
    try {
      this.objects[id] = await serialize(handle, {
        accessGetter:this.accessGetter, unenumerable:this.unenumerable, symbol:this.unenumerable, timeout:1000
      });
      this.lazyEvaluation = false;
      localRender.call(this,preview);
    } catch {
      // Navigation releases handles from the previous execution context.
      // Keep the captured preview available for historical logs.
      this.objects[id] = obj;
      localRender.call(this,preview);
    } finally {
      this.lazyEvaluation = lazy;
      this.objects[id] = obj;
    }
  };
  return (value, id) => { if (value !== null && typeof value === "object") handles.set(value,id); return value; };
}
