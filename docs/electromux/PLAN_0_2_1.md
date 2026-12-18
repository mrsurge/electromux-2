# 0.2.1 — interactive documents for native surfaces

**Release gate.** Finish the current 0.1.x alpha implementation, ship the new TE2 Android version, and commit and tag the 0.2 baseline. Begin this work after that gate. Use the tagged build as the reference for Electron results, Android presentation and packaged ARM64 size.

**First deliverable.** Declare a native picker dialog in HTML markup, find and change its controls from Electron main-process JavaScript while it is open, and handle events at the dialog root. The same document operations should let a taskbar insert, reorder and remove buttons as Electron windows come and go.

## Ownership and data flow

1. The host opens a document for one native surface. Lexbor owns its ordered element and text tree. Initial markup, fragment parsing and scripted creation use one element registry mapping semantic types to existing Android presenters. Parse markup as inert UI data. Application behavior comes from registered JS listeners. Measure the cost of adding the pinned Lexbor HTML/DOM modules to the current core/CSS build.
2. Bind the document directly into Electron's **main-process V8 context** as an explicitly acquired object. Keep Chromium's renderer document and its ordinary Electron IPC path. The application-facing binding name is an implementation decision. WebF's command buffer is a reference for batching structural mutations, property changes and listener disposal. See the local reference in `/path/to/webf/openwebf-webf-2881a6e/bridge/foundation/ui_command_buffer.cc`.
3. Give each node an opaque handle scoped to its document. Cache its JS wrapper so repeated queries and moves preserve identity. A detached node held by JS keeps its listeners and may be reinserted. Keep CSS IDs, surface catalog IDs, Android View instances, and Electron command IDs, response indices and cancellation tokens distinct. The presenter binds a row to an actual file entry and a task button to an actual window.
4. Apply mutations to the document synchronously. Resolve affected styles and flush ordered create, move, update and remove operations to Java in batches. Flush the initial hierarchy before first show. Java owns measurement, painting, accessibility and input. A recycled row resolves its current node handle at event time. Decoration wrappers are private to the presenter so adding a shadow cannot change selector results.
5. Tie document lifetime to its logical surface. On supported Activity recreation, bind the live tree to fresh native Views. On dismissal or owner destruction, retire the presentation generation and discard queued callbacks for it. Deliver standard Electron results through the existing presenter once. Exercise cancellation during dispatch and cleanup of listeners and wrappers on close.

## Script contract

| Capability | 0.2.1 behavior |
| --- | --- |
| Find | Document exposes `getElementById()`, `querySelector()` and `querySelectorAll()`. Elements expose both query methods over their subtree, plus `matches()` and `closest()`. Return the first match in tree order or null for single lookups, and a static ordered collection for all matches. |
| Traverse and mutate | Expose `parentElement`, live `children` and `childNodes`, document factories `createElement()` and `createTextNode()`, and `appendChild()`, `insertBefore()`, `remove()`, `replaceChildren()` and `textContent` on applicable nodes. Preserve text-node order. Moving an existing node preserves its wrapper, live state and listeners. Validate hierarchy changes before applying them. |
| Markup | Parse initial HTML and implement the `innerHTML` setter with contextual fragment parsing. Replace children in one mutation batch. Given equivalent markup or factory calls, compare semantic nodes, attributes, styles and widget behavior. |
| Attributes and inline styles | Expose `id`, `className`, `classList.add/remove/toggle/contains()`, `getAttribute()`, `setAttribute()`, `hasAttribute()`, `removeAttribute()`, `style.setProperty()` and `style.removeProperty()`. Removing a declaration reveals the next applicable cascade value. |
| Events | Implement `addEventListener()`, `removeEventListener()`, `dispatchEvent()`, `Event`, and `CustomEvent` with `detail`. Snapshot the route for capture, target and bubbling. Support `target`, `currentTarget`, `stopPropagation()` and `preventDefault()` for cancelable actions. Return the cancellation result from dispatch. |
| Live controls | Expose `hidden`, `disabled`, `value`, `checked`, `focus()`, `blur()` and `document.activeElement` as applicable. Publish native state before dispatch. A checkbox listener reads the new checked value. An edit emits `input` as the user types and `change` on commit. A picker emits `change` on committed selection. Support native `click`, focus and blur, including capture at the root and bubbling `focusin` and `focusout`. Suppress feedback from programmatic writes echoed by native widget callbacks. |

Use the [DOM Standard](https://dom.spec.whatwg.org/) as the behavioral reference for trees, queries and dispatch, and the [HTML control specification](https://html.spec.whatwg.org/multipage/input.html) for live control state and editing events. Qualify the listed subset operation by operation.

## CSS and layout

Use one selector parser and matcher for stylesheet rules, queries, `matches()` and `closest()`. Extend the current universal, semantic type, ID, class, compound and selector-list vocabulary with **descendant and direct-child combinators**. For example, `file-picker > .actions button` matches a button inside an actions container directly under the picker. Preserve existing specificity, source order, hint precedence and theme fallback. Report unsupported selector syntax to the caller. Re-evaluate affected descendants when an ancestor changes class or ID, when an attribute affects state, or when a subtree moves. See the [native styling contract](NATIVE_STYLING_FOUNDATION.md) and [surface inventory](UI_SURFACE_INVENTORY.md).

Define the native surface viewport as its allocated inner layout width in logical CSS pixels after external margins, decorations and system insets, before child layout. Evaluate width-based `@media (min-width: …)` and `(max-width: …)` against that allocation. Re-evaluate on resize alongside the existing light/dark rules. Use Android layout to implement a bounded first layout case: an actions group switches between a row and a column at a breakpoint. Proposed CSS mapping is `display: flex` with `flex-direction: row | column` on supported groups. Verify that changing child layout cannot feed back into the breakpoint width. Responsive behavior works without a synchronous JavaScript measurement call.

## First end-to-end acceptance fixture

Start a real native filesystem picker with this representative markup. The host attaches Open to its existing Electron acceptance command and validates the selected path when the user confirms.

```html
<file-picker id="picker">
  <input id="filename" type="text">
  <div id="files"></div>
  <div class="actions"><button id="open" disabled>Open</button></div>
</file-picker>
```

1. Acquire the document in main-process JS. Query the picker root, list and Open button. Register one bubbling click listener on the list and a listener on the dialog root. Replace the rows while visible using `replaceChildren()`. Create labels from filesystem names with `textContent`.
2. Tap a label nested in a new row. The list listener uses `event.target.closest('.file-row')` to select its entry and enable Open. The root receives the event with its original target and reads the updated state. Repeat after moving a row and replacing the list. Verify listener identity, event order and rejection of stale native row callbacks.
3. Type a filename, observe input and commit events, then exercise keyboard focus and checkbox state in the control fixture. Cancel one cancelable action from the root. Confirm a valid selection returns exactly one standard Electron result with the real path. Exercise Cancel and owner destruction through the same presenter.
4. Match the action buttons through both CSS and JS. Change an ancestor class, reparent a button, replace a fragment, and remove an inline override. Compare matched nodes and rendered styles after each mutation. Resize across the breakpoint in both directions and verify button visibility, focus and selection.
5. Use a small taskbar fixture as a reuse check. Add a button for a second window, update its title, reorder it, activate it through a delegated click, then remove it on close. Verify window identity and activation order independently of the button's CSS ID.

## Implementation order and exit criteria

- [ ] **Tree and bindings.** Pin and build the required Lexbor modules. Compare parsed and scripted trees, wrapper lifetime, scoped queries and event dispatch against focused reference cases. Record APK size delta from a matched build.
- [ ] **Styles and layout.** Introduce the shared tree matcher, invalidation and surface-width media evaluation. Run existing native styling fixtures and the new descendant, child and breakpoint cases.
- [ ] **Android presenter.** Bind existing dialog and picker widgets, batch mutations and route native events through the logical tree. Test state-before-event, cancelable defaults, detach/reattach and callbacks arriving after dismissal.
- [ ] **Release qualification.** Run the live picker fixture first, then the taskbar reuse case and existing Electron dialog/picker API regressions on the ARM64 Termux build. Record results against the 0.2 baseline and document the supported markup, CSS and JS surface.
