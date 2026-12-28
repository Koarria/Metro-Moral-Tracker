'use strict';

const DEFAULT_STYLE = Object.freeze({color: '#ffffff', size: 52, label: false, outline: true, prefix: '', suffix: ''});

function cleanText(value) {
  // Same one-line, Unicode code-point limit as the launcher.
  const text = (value || '').replace(/[\x00-\x20\x7f-\x9f\u00a0\u1680\u2000-\u200a\u2028\u2029\u202f\u205f\u3000\ufeff]+/gu, ' ');
  return Array.from(text.trim()).slice(0, 64).join('').trimEnd();
}

function parseStyle(search) {
  const p = new URLSearchParams(search);
  let color = (p.get('color') || '').replace(/^#/, '');
  const rawSize = p.get('size') || '';
  const size = /^[0-9]{1,3}$/.test(rawSize) ? Number(rawSize) : DEFAULT_STYLE.size;
  return {
    color: /^[0-9a-f]{6}$/i.test(color) ? '#' + color.toLowerCase() : DEFAULT_STYLE.color,
    size: size >= 16 && size <= 160 ? size : DEFAULT_STYLE.size,
    label: !p.has('prefix') && p.get('label') === '1',
    outline: p.get('outline') !== '0',
    prefix: p.has('prefix') ? cleanText(p.get('prefix')) : '',
    suffix: cleanText(p.get('suffix'))
  };
}

// The 110-point threshold is evaluated against the signed in-game total,
// not merely the sum of all positive events. Keep negatives and rollbacks.
function counterText(snapshot, style) {
  const live = snapshot && snapshot.available === true && Number.isSafeInteger(snapshot.score);
  const target = snapshot && Number.isSafeInteger(snapshot.threshold) && snapshot.threshold > 0
    ? snapshot.threshold : 110;
  const prefix = style.prefix || (style.label ? 'Erhalten' : '');
  return (prefix ? prefix + ' ' : '') + (live ? String(snapshot.score) : '—') + ' / ' + target
    + (style.suffix ? ' ' + style.suffix : '');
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

  // Preserve the original sizing without custom text. Otherwise measure the
  // actual rendered line so the whole label fits, even with wide characters.
  function fit() {
    counter.style.removeProperty('font-size');
    const width = Math.max(1, document.documentElement.clientWidth - 8);
    const height = Math.max(1, document.documentElement.clientHeight - 8);
    const fits = () => {
      const rect = counter.getBoundingClientRect();
      return rect.width <= width && rect.height <= height;
    };
    if (fits()) return;
    // Search using actual bounds rather than character-count estimates;
    // font hinting, fallback fonts and emoji can change the measured width.
    let low = 1, high = parseFloat(window.getComputedStyle(counter).fontSize);
    while (high - low > 0.1) {
      const mid = (low + high) / 2;
      counter.style.fontSize = mid + 'px';
      if (fits()) low = mid;
      else high = mid;
    }
    counter.style.fontSize = Math.max(1, Math.floor(low * 10) / 10) + 'px';
  }
  const hasCustomText = Boolean(style.prefix || style.suffix);
  if (hasCustomText) {
    counter.classList.add('with-custom-text');
    window.addEventListener('resize', fit);
  }

  function render(snapshot) {
    const value = counterText(snapshot, style);
    if (counter.textContent !== value) {
      counter.textContent = value;
      if (hasCustomText) fit();
    }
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
