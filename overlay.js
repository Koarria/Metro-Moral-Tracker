'use strict';

class SpoilerVisibility {
  constructor() {
    this.defaultShow = false;
    this.requested = false;
    this.chapter = null;
    this.lastKnown = null;
  }
  get visible() { return this.chapter !== null && this.requested; }
  update(available, chapter) {
    const current = available && chapter ? chapter : null;
    if (current !== null && this.lastKnown !== current) {
      this.requested = this.defaultShow;
      this.lastKnown = current;
    }
    this.chapter = current;
    return this.visible;
  }
  toggle() {
    if (this.chapter !== null) this.requested = !this.requested;
    return this.visible;
  }
  setDefault(show) {
    if (show !== this.defaultShow) {
      this.defaultShow = show;
      this.requested = show;
    }
    return this.visible;
  }
}

if (typeof module !== 'undefined' && module.exports) {
  module.exports = {SpoilerVisibility};
} else {
  const el = id => document.getElementById(id);
  const visibility = new SpoilerVisibility();
  const statusColors = new Set(['done', 'partial', 'open', 'penalty', 'avoid']);
  const forecastColors = new Set(['reached', 'possible', 'insufficient', 'unknown']);
  let data = null;
  let taskKey = '';
  let pending = false;

  function setText(id, value) { el(id).textContent = value == null ? '' : String(value); }
  function showTasks() {
    const visible = visibility.visible && data && data.available;
    const button = el('spoilerButton');
    button.disabled = visibility.chapter === null;
    button.textContent = visible ? 'Spoiler ausblenden' : 'Spoiler anzeigen';
    button.setAttribute('aria-expanded', visible ? 'true' : 'false');
    el('spoilers').hidden = !visible;
    if (!visible) {
      el('tasks').replaceChildren(); setText('note', ''); el('note').hidden = true; taskKey = '';
      return;
    }
    const stats = data.task_summary;
    setText('taskHeader', 'Moral-Aufgaben · ' + stats.positive_done + '/' + stats.positive_total + ' Plus-Ereignisse · ' + stats.negative_done + ' Minustrigger');
    setText('note', data.note);
    el('note').hidden = !data.note;
    const key = JSON.stringify([data.chapter_id, data.tasks]);
    if (key === taskKey) return;
    const fragment = document.createDocumentFragment();
    for (const t of data.tasks) {
      const row = document.createElement('article');
      row.className = 'task ' + (statusColors.has(t.status) ? t.status : 'open');
      const title = document.createElement('div'); title.className = 'task-title'; title.textContent = t.title;
      const hint = document.createElement('div'); hint.className = 'task-hint'; hint.textContent = t.hint;
      row.append(title, hint);
      if (t.uncertainty) {
        const note = document.createElement('div');
        note.className = 'uncertain'; note.textContent = t.uncertainty; row.append(note);
      }
      fragment.append(row);
    }
    el('tasks').replaceChildren(fragment);
    taskKey = key;
  }

  function render(snapshot) {
    data = snapshot;
    const live = Boolean(snapshot && snapshot.available);
    visibility.update(live, live ? snapshot.chapter_id : null);
    setText('status', snapshot ? snapshot.message : 'Tracker nicht erreichbar');
    el('status').className = live ? 'live' : '';
    setText('score', live ? snapshot.score : '—');
    setText('threshold', '/ ' + (snapshot ? snapshot.threshold : 110));
    const progress = el('progress');
    progress.max = snapshot ? snapshot.threshold : 110;
    progress.value = live ? Math.max(0, Math.min(progress.max, snapshot.score)) : 0;
    setText('breakdown', live ? '+' + snapshot.positive + ' erhalten · −' + snapshot.negative + ' verloren' : 'Kein aktueller Wert');
    setText('ending', live ? snapshot.ending : '');
    el('ending').className = 'ending ' + (live ? (snapshot.score >= snapshot.threshold ? 'reached' : 'possible') : 'muted');
    setText('chapter', live ? snapshot.chapter : 'Warte auf Spiel …');
    const chapter = live && snapshot.chapter_points;
    setText('chapterPoints', chapter ? '+' + chapter.positive + ' / ' + chapter.maximum + ' Plus · −' + chapter.negative + ' · Netto ' + (chapter.net >= 0 ? '+' : '') + chapter.net : '—');
    const f = live && snapshot.forecast;
    setText('forecast', f ? f.text : '');
    el('forecast').className = f && forecastColors.has(f.status) ? f.status : 'muted';
    setText('forecastNumbers', f && f.remaining_upper !== null ?
      'Rest + bis ' + f.remaining_upper + ' · fehlen ' + f.missing + ' · Obergrenze ' + f.final_upper : '');
    showTasks();
  }

  el('spoilerButton').addEventListener('click', () => { visibility.toggle(); showTasks(); });
  el('spoilerMode').addEventListener('change', event => { visibility.setDefault(event.target.value === 'show'); showTasks(); });

  async function poll() {
    if (pending) return;
    pending = true;
    const controller = new AbortController();
    const timeout = setTimeout(() => controller.abort(), 2500);
    try {
      const response = await fetch('/state', {cache: 'no-store', signal: controller.signal});
      if (!response.ok) throw new Error('HTTP ' + response.status);
      render(await response.json());
    } catch (error) {
      render(null);
    } finally {
      clearTimeout(timeout);
      pending = false;
    }
  }
  poll();
  setInterval(poll, 750);
}
