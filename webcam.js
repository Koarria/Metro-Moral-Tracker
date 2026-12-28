'use strict';

const DEFAULT_STYLE = Object.freeze({color: '#ffffff', size: 52, label: false, outline: true});

function parseStyle(search) {
  const p = new URLSearchParams(search);
  let color = (p.get('color') || '').replace(/^#/, '');
  const rawSize = p.get('size') || '';
  const size = /^[0-9]{1,3}$/.test(rawSize) ? Number(rawSize) : DEFAULT_STYLE.size;
  return {
    color: /^[0-9a-f]{6}$/i.test(color) ? '#' + color.toLowerCase() : DEFAULT_STYLE.color,
    size: size >= 16 && size <= 160 ? size : DEFAULT_STYLE.size,
    label: p.get('label') === '1',
    outline: p.get('outline') !== '0'
  };
}

// The 110-point threshold is evaluated against the signed in-game total,
// not merely the sum of all positive events. Keep negatives and rollbacks.
function counterText(snapshot, style) {
  const live = snapshot && snapshot.available === true && Number.isSafeInteger(snapshot.score);
  const target = snapshot && Number.isSafeInteger(snapshot.threshold) && snapshot.threshold > 0
    ? snapshot.threshold : 110;
  return (style.label ? 'Erhalten ' : '') + (live ? String(snapshot.score) : '—') + ' / ' + target;
}

if (typeof module !== 'undefined' && module.exports) {
  module.exports = {parseStyle, counterText};
} else {
  const style = parseStyle(window.location.search);
  const counter = document.getElementById('counter');
  // CSSOM assignment does not require allowing unsafe-inline styles in CSP.
  document.documentElement.style.setProperty('--counter-color', style.color);
  document.documentElement.style.setProperty('--counter-size', style.size + 'px');
  if (style.outline) counter.classList.add('outline');
  if (style.label) counter.classList.add('with-label');

  function render(snapshot) {
    const value = counterText(snapshot, style);
    if (counter.textContent !== value) counter.textContent = value;
  }

  let pending = false;
  async function poll() {
    if (pending) return;
    pending = true;
    const controller = new AbortController();
    const timeout = setTimeout(() => controller.abort(), 2500);
    try {
      const response = await fetch('/counter-state', {cache: 'no-store', signal: controller.signal});
      if (!response.ok) throw new Error('HTTP ' + response.status);
      render(await response.json());
    } catch (error) {
      render(null);
    } finally {
      clearTimeout(timeout);
      pending = false;
    }
  }
  render(null);
  poll();
  setInterval(poll, 750);
}
