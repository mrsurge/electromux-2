window.addEventListener('load', () => {
  const image = document.querySelector('#image');
  document.title = JSON.stringify({
    script: 'loaded',
    color: getComputedStyle(document.querySelector('#probe')).color,
    image: image.complete && image.naturalWidth === 2,
    requireType: typeof require,
    search: location.search,
    hash: location.hash
  });
});
