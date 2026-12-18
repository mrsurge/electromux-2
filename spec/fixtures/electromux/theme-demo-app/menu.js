async function installDemoMenu(frost) {
  if (document.querySelector('#theme-tools')) return;
  const theme = frost ? 'Frost' : 'Slate';
  const tools = document.createElement('aside');
  tools.id = 'theme-tools';
  tools.innerHTML = '<button id="theme-toggle" aria-label="Demo menu" aria-expanded="false" aria-controls="theme-panel"></button><nav id="theme-panel" aria-label="Demo sections" hidden></nav>';
  document.body.append(tools);
  const toggle = tools.querySelector('button');
  const panel = tools.querySelector('nav');
  const icon = d => '<svg aria-hidden="true" width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="'+d+'"/></svg>';
  toggle.innerHTML = icon('M3 6h18M3 12h18M3 18h18');
  const switcher = document.createElement('button');
  switcher.id = 'switch-theme';
  switcher.textContent = theme + ' · Switch to ' + (frost ? 'Slate' : 'Frost');
  document.querySelector('h1').textContent = theme;
  document.querySelector('h1').after(switcher);
  const groups = {
    Windows: { 'Application windows': '#second-window', 'Dialog examples': '[data-presentation]' },
    Controls: { 'Browser dropdowns': '#browser-fallbacks', Pickers: { 'File picker': '#standard-picker', 'Save picker': '#save-picker' } },
    'Page size': '#page-scale-demo',
  };
  const stack = [{ items: groups }];
  function close() {
    panel.hidden = true;
    toggle.setAttribute('aria-expanded','false');
    stack.length = 1;
    toggle.focus({ preventScroll:true });
  }
  function back() {
    if (stack.length === 1) return close();
    const { label } = stack.pop();
    render(-1, label);
  }
  function render(direction, restore) {
    const list = document.createElement('div');
    function add(label, action, arrow) {
      const button = document.createElement('button');
      button.type = 'button';
      button.textContent = label;
      if (arrow) button.insertAdjacentHTML(arrow === 'left' ? 'afterbegin' : 'beforeend',
        icon(arrow === 'left' ? 'M15 5l-7 7 7 7' : 'M9 5l7 7-7 7'));
      button.onclick = action;
      list.append(button);
      return button;
    }
    if (stack.length > 1) add('Back', back, 'left');
    let focus;
    for (const [label, target] of Object.entries(stack.at(-1).items)) {
      const branch = typeof target === 'object';
      const button = add(label, () => {
        if (branch) { stack.push({ label, items:target }); render(1); }
        else {
          close();
          const node = document.querySelector(target);
          node?.scrollIntoView({ block:'center' });
          node?.focus({ preventScroll:true });
        }
      }, branch && 'right');
      if (label === restore) focus = button;
    }
    panel.replaceChildren(list);
    if (!matchMedia('(prefers-reduced-motion: reduce)').matches)
      list.animate([{ opacity:0, transform:'translateX('+direction*20+'px)' },
        { opacity:1, transform:'translateX(0)' }], { duration:175, easing:'ease-out' });
    (focus || list.firstElementChild).focus({ preventScroll:true });
  }
  toggle.onclick = () => {
    if (!panel.hidden) return close();
    panel.hidden = false;
    toggle.setAttribute('aria-expanded','true');
    render(1);
  };
  document.addEventListener('keydown', event => {
    if (event.key === 'Escape' && !panel.hidden) { event.preventDefault(); back(); }
  });
  tools.addEventListener('click', event => event.stopPropagation());
  document.addEventListener('pointerdown', event => {
    if (!panel.hidden && !tools.contains(event.target)) close();
  });
  const menuCheck = document.querySelector('#menu-bar-visible');
  if (menuCheck) menuCheck.checked = false;
  return new Promise(resolve => {
    switcher.onclick = () => { switcher.disabled = true; resolve('switch'); };
  });
}
