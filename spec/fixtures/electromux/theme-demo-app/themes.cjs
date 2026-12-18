// Shared appearance roles for the native stylesheet and Chromium documents.
const themes = {
  slate: {
    radius: 12, control: 8,
    light: { page:'#f4f5f7', panel:'#ffffff', ink:'#20252d', muted:'#545e6d', well:'#eef0f3', button:'#e6e9ee', hover:'#dce1e8', accent:'#365d86', onAccent:'#ffffff', selection:'#d8e6f4', line:'#20252d19', chrome:'#e9ecf0', menu:'#ffffff' },
    dark: { page:'#202329', panel:'#2c3037', ink:'#f3f4f6', muted:'#bbc1ca', well:'#23262c', button:'#41464f', hover:'#505761', accent:'#a9c8e8', onAccent:'#162b41', selection:'#3c5269', line:'#ffffff19', chrome:'#292c32', menu:'#30343b' },
  },
  frost: {
    radius: 10, control: 6,
    light: { page:'#d9eaf3', panel:'#eaf3f8', ink:'#173448', muted:'#476475', well:'#dce9f0', button:'#d3e3ec', hover:'#c3d9e5', accent:'#395f78', onAccent:'#ffffff', selection:'#bad8e7', line:'#17344820', chrome:'#dcedf578', menu:'#e4f3fba8' },
    dark: { page:'#203342', panel:'#293f50', ink:'#e9f5ff', muted:'#b5cad7', well:'#203342', button:'#385163', hover:'#476477', accent:'#add5e8', onAccent:'#183546', selection:'#405e70', line:'#ddecf320', chrome:'#30485888', menu:'#263b4ba8' },
  },
};

function browserTokens(theme) {
  function variables(colors) {
    return Object.entries(colors).map(([name,value]) => '--'+name+':'+value+';').join('\n');
  }
  return ':root {--radius:'+theme.radius+'px;--control:'+theme.control+'px;'+variables(theme.light)+'}\n'
    + '@media (prefers-color-scheme:dark) {:root {'+variables(theme.dark)+'}}';
}

module.exports = { themes, browserTokens };
