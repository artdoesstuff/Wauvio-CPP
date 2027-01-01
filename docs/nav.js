/* Wauvio docs — sidebar, theme, C++ highlighting and page helpers (v2.22.0).
   The sidebar is built here (not in every page), and its scroll position, open groups and
   search text are remembered between pages so it does not reset when you navigate. */
(function () {
  'use strict';
  var NAV = [{"group": "Overview", "items": [["index", "Wauvio documentation"], ["getting-started", "Getting started"], ["architecture", "Architecture"], ["showcases", "Showcases"], ["tools", "Tools"], ["changelog", "What’s new (v2.22.0)"]]}, {"group": "Guides & examples", "items": [["guide-concepts", "Concepts for beginners"], ["guide-core", "Core guide"], ["guide-music", "Music layer guide"], ["guide-fx", "FX guide"], ["guide-midi", "MIDI & SoundFont guide"], ["guide-compose", "Compose guide"], ["guide-sfx", "SFX guide"], ["guide-vocal", "Vocal guide"]]}, {"group": "Core engine (wauvio/core)", "items": [["core", "Core overview"], ["core-common", "common.hpp — buffers, config, panning"], ["core-osc", "osc.hpp — oscillators and noise"], ["core-env", "env.hpp — envelopes"], ["core-mod", "mod.hpp — LFO and automation"], ["core-filter", "filter.hpp — filters and EQ"], ["core-synth", "synth.hpp — FM and polyphony"], ["core-fx-basic", "fx_basic.hpp — basic effects"], ["core-theory", "theory.hpp — notes and frequencies"], ["core-seq", "seq.hpp — notes, tracks, sequencing"], ["core-io", "io.hpp — WAV export and playback"]]}, {"group": "Music layer (wauvio/ext)", "items": [["ext", "Music layer overview"], ["ext-core", "Core types — notes, instruments, arrangements"], ["ext-modeling", "Modeled instruments"], ["ext-sampling", "Sampling"], ["ext-render", "Rendering and WAV output"], ["ext-files", "File conversion (wauvio/ext/files)"], ["ext-genre", "Genre system"], ["presets", "Preset formats (.winst / .wsfx / .wgp / .wmgp)"], ["ext-instruments", "Instrument catalog"]]}, {"group": "FX suite (wauvio/fx)", "items": [["fx", "FX suite overview"], ["fx-core", "Effect, Chain and DSP utilities"], ["fx-eq-dynamics", "EQ and dynamics"], ["fx-saturation", "Saturation, tape and vinyl"], ["fx-modulation-delay-stereo", "Modulation, delay, stereo and vocoder"], ["fx-reverb", "Reverb"], ["fx-mastering", "Loudness and mastering"], ["fx-mixer", "Mixer and bridges"]]}, {"group": "MIDI layer (wauvio/midi)", "items": [["midi", "MIDI layer overview"], ["midi-core", "MIDI file model"], ["midi-resolution", "Instrument resolution and General MIDI map"], ["midi-track", "Loading, rendering and writing"], ["midi-genre", "MIDI genre system"]]}, {"group": "SoundFont (wauvio/sf2)", "items": [["sf2", "SoundFont (SF2) support"]]}, {"group": "Compose engine (wauvio/compose)", "items": [["compose", "Compose engine overview"], ["compose-building-blocks", "Keys, chords, progressions, motifs and melodies"], ["compose-wcp", "The .wcp format"], ["compose-songs", "Composer, sections and songs"], ["compose-tools", "MIDI export, mastering and the example"]]}, {"group": "SFX engine (wauvio/sfx)", "items": [["sfx", "SFX engine overview"], ["sfx-recipes", "Recipes, trajectories and modulators"], ["sfx-engine", "Render engine"], ["sfx-presets", "Presets, Effect and Layered"], ["sfx-params", "Parameter dictionary"], ["sfx-tool", "wauvio_sfx_tool (command line)"], ["sfx-examples", "Examples"]]}, {"group": "SFX preset catalog", "items": [["sfx-catalog", "Catalog index"], ["sfx-cat-risers", "Risers & Sweeps"], ["sfx-cat-impacts", "Impacts & Transitions"], ["sfx-cat-glitch", "Glitch & Digital"], ["sfx-cat-textures", "Textures & Atmospheres"], ["sfx-cat-bass", "Bass FX"], ["sfx-cat-ear-candy", "Ear Candy & Ornaments"], ["sfx-cat-vocal", "Vocal Production FX"], ["sfx-cat-rhythmic", "Rhythmic FX"], ["sfx-cat-percussion", "Synthetic Percussion & Cymbals"], ["sfx-cat-experimental", "Experimental & Extreme"], ["sfx-cat-tonal", "Musical Motion & Tonal FX"], ["sfx-cat-reverses", "Reverses, Tails & Transitions"], ["sfx-cat-nature", "Nature & Weather"], ["sfx-cat-scifi", "Sci-Fi & Tech"], ["sfx-cat-game", "Game & UI Sounds"], ["sfx-cat-foley", "Foley & Everyday Objects"], ["sfx-cat-cinematic", "Cinematic & Horror"], ["sfx-cat-action", "Weapons & Action"], ["sfx-cat-machines", "Machines & Vehicles"], ["sfx-cat-magic", "Magic & Fantasy"], ["sfx-cat-cartoon", "Cartoon & Comedy"], ["sfx-cat-ambience", "Ambience & Rooms"]]}, {"group": "Score DSL (wauvio/score)", "items": [["score", "Score DSL (.wscore)"]]}, {"group": "Audio analysis (wauvio/analyze)", "items": [["analyze", "Audio analysis"]]}, {"group": "Real-time streaming (wauvio/stream)", "items": [["stream", "Streaming and stem export"]]}, {"group": "Vocal engine (wauvio/vocal)", "items": [["vocal", "Vocal engine overview"], ["vocal-v3", "v3 — Singer API"], ["vocal-v3-style", "v3 — Style, curves and lanes"], ["vocal-lyrics", "Lyric input (kana, romaji, phonemes)"], ["vocal-v3-expression", "v3 — Expression, ornaments and events"], ["vocal-v3-voices", "v3 — Voices, personas and voicebanks"], ["vocal-v3-synthesis", "v3 — Synthesis pipeline"], ["vocal-v3-ensemble-fx", "v3 — Ensemble, FX chain and mic"], ["vocal-tools", "Vocal tools"], ["vocal-v4", "v4 — Hybrid spectral engine (optional)"], ["vocal-v2", "v2 — differences from v1"], ["vocal-v1", "v1 — the original singer"]]}, {"group": "Voice retune (wauvio/retune)", "items": [["retune", "Retune & voicebank seeding"]]}, {"group": "Melovio Studio (wauvio/melovio)", "items": [["melovio", "Melovio (.mvp & .mvc) support"]]}];
  var KEY_OPEN = 'wauvio-docs:open', KEY_SCROLL = 'wauvio-docs:scroll', KEY_Q = 'wauvio-docs:q', KEY_THEME = 'wauvio-docs:theme';
  function get(s, k) { try { return s.getItem(k); } catch (e) { return null; } }
  function set(s, k, v) { try { s.setItem(k, v); } catch (e) {} }
  // Links to pages leave out .html, which GitHub Pages finds by itself. A plain folder or a simple local server
  // does not, so the links get it back there.
  var LOCAL = location.protocol === 'file:' || /^(localhost|127\.0\.0\.1|\[::1\])$/.test(location.hostname);
  var page = location.pathname.split('/').pop().replace(/\.html$/, '') || 'index';
  if (!LOCAL && /\.html$/.test(location.pathname)) {
    try { history.replaceState(history.state, '', (page === 'index' ? './' : page) + location.search + location.hash); } catch (e) {}
  }
  function url(p) { return p === 'index' ? './' : p; }
  function fixLocalLinks() {
    if (!LOCAL) return;
    document.querySelectorAll('a[href]').forEach(function (a) {
      var m = /^(\.\/|[\w-]+)(#.*)?$/.exec(a.getAttribute('href'));
      if (m) a.setAttribute('href', (m[1] === './' ? 'index' : m[1]) + '.html' + (m[2] || ''));
    });
  }

  /* ---- theme ---- */
  function applyTheme(t) { if (t) document.documentElement.setAttribute('data-theme', t); else document.documentElement.removeAttribute('data-theme'); }
  function currentTheme() {
    var t = document.documentElement.getAttribute('data-theme');
    return t || (window.matchMedia && matchMedia('(prefers-color-scheme: dark)').matches ? 'dark' : 'light');
  }

  /* ---- top bar ---- */
  var layout = document.querySelector('.layout');
  var bar = document.createElement('header');
  bar.className = 'topbar';
  bar.innerHTML = '<button class="iconbtn" id="menu-btn" aria-label="Toggle navigation">☰</button>' +
    '<a class="brand" href="./"><span class="logo"><svg viewBox="0 0 24 24" aria-hidden="true"><path d="M3 12h3l2-6 4 12 3-8 2 2h4"/></svg></span>Wauvio Docs</a>' +
    '<a class="ver-badge" href="changelog" title="View v2.22.0 changelog">v2.22.0</a>' +
    '<span class="spacer"></span>' +
    '<button class="kbd-hint" id="search-hint" type="button">Filter pages <kbd>/</kbd></button>' +
    '<button class="iconbtn" id="theme-btn" aria-label="Toggle theme"></button>';
  document.body.insertBefore(bar, layout);

  var scrim = document.createElement('div');
  scrim.className = 'scrim';
  scrim.addEventListener('click', function () { document.body.classList.remove('menu'); });
  document.body.appendChild(scrim);

  var themeBtn = document.getElementById('theme-btn');
  function paintThemeBtn() { themeBtn.textContent = currentTheme() === 'dark' ? '☀' : '☾'; }
  themeBtn.addEventListener('click', function () {
    var t = currentTheme() === 'dark' ? 'light' : 'dark';
    applyTheme(t); set(localStorage, KEY_THEME, t); paintThemeBtn();
  });
  paintThemeBtn();
  document.getElementById('menu-btn').addEventListener('click', function () { document.body.classList.toggle('menu'); });

  /* ---- sidebar ---- */
  var side = document.getElementById('sidebar');
  var saved = {};
  try { saved = JSON.parse(get(localStorage, KEY_OPEN) || '{}'); } catch (e) {}
  var html = '<div class="search"><input id="q" type="search" placeholder="Filter pages…" aria-label="Filter pages" autocomplete="off"></div>' +
    '<a class="navtop' + (page === 'verify' ? ' cur" aria-current="page' : '') + '" href="verify">' +
    '<svg viewBox="0 0 24 24" aria-hidden="true"><path d="M3 12h2l2-5 3 10 2-5h2M15 15l2.5 2.5L22 12"/></svg>Verify audio</a>';
  NAV.forEach(function (g, gi) {
    var hasCur = g.items.some(function (it) { return it[0] === page; });
    var open = hasCur || saved[g.group] === true || (saved[g.group] === undefined && gi === 0);
    html += '<div class="grp' + (open ? ' open' : '') + '" data-g="' + g.group.replace(/"/g, '&quot;') + '"><button type="button" aria-expanded="' + open + '">' + esc(g.group) + '</button><ul>';
    g.items.forEach(function (it) {
      html += '<li><a href="' + url(it[0]) + '"' + (it[0] === page ? ' class="cur" aria-current="page"' : '') + '>' + esc(it[1]) + '</a></li>';
    });
    html += '</ul></div>';
  });
  html += '<div class="nores" id="nores">No matching pages.</div>';
  side.innerHTML = html;
  function slug(k) { return k.toLowerCase().replace(/[^a-z0-9]+/g, '-').replace(/^-|-$/g, ''); }
  function esc(s) { return String(s).replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;'); }

  side.addEventListener('click', function (e) {
    var b = e.target.closest('.grp > button');
    if (b) {
      var g = b.parentNode; g.classList.toggle('open');
      b.setAttribute('aria-expanded', g.classList.contains('open'));
      saved[g.getAttribute('data-g')] = g.classList.contains('open');
      set(localStorage, KEY_OPEN, JSON.stringify(saved));
      return;
    }
    if (e.target.closest('a')) { saveOpen(); set(sessionStorage, KEY_SCROLL, String(side.scrollTop)); }
  });
  function saveOpen() {
    if (q && q.value.trim()) return;
    side.querySelectorAll('.grp').forEach(function (g) { saved[g.getAttribute('data-g')] = g.classList.contains('open'); });
    set(localStorage, KEY_OPEN, JSON.stringify(saved));
  }

  fixLocalLinks();

  /* ---- persistent scroll ---- */
  var stored = parseInt(get(sessionStorage, KEY_SCROLL), 10);
  var cur = side.querySelector('a.cur');
  if (!isNaN(stored)) side.scrollTop = stored;
  if (cur) {
    var top = cur.offsetTop, h = side.clientHeight;
    if (top < side.scrollTop || top + cur.offsetHeight > side.scrollTop + h) side.scrollTop = Math.max(0, top - h / 3);
  }
  var tick = null;
  side.addEventListener('scroll', function () {
    if (tick) return; tick = setTimeout(function () { tick = null; set(sessionStorage, KEY_SCROLL, String(side.scrollTop)); }, 120);
  });
  window.addEventListener('pagehide', function () { saveOpen(); set(sessionStorage, KEY_SCROLL, String(side.scrollTop)); });

  /* ---- filter ---- */
  var q = document.getElementById('q'), nores = document.getElementById('nores');
  var searchHint = document.getElementById('search-hint');
  if (searchHint) searchHint.addEventListener('click', function () { q.focus(); q.select(); });
  function filter() {
    var t = q.value.trim().toLowerCase(), any = false;
    side.querySelectorAll('.grp').forEach(function (g) {
      var shown = 0;
      g.querySelectorAll('li').forEach(function (li) {
        var m = !t || li.textContent.toLowerCase().indexOf(t) >= 0;
        li.classList.toggle('hide', !m); if (m) shown++;
      });
      g.style.display = shown ? '' : 'none';
      if (t) g.classList.add('open'); else g.classList.toggle('open', saved[g.getAttribute('data-g')] === true || !!g.querySelector('a.cur'));
      if (shown) any = true;
    });
    var topLink = side.querySelector('.navtop'), hit = !t || topLink.textContent.toLowerCase().indexOf(t) >= 0;
    topLink.style.display = hit ? '' : 'none'; if (hit) any = true;
    nores.style.display = any ? 'none' : 'block';
    set(sessionStorage, KEY_Q, q.value);
  }
  q.value = get(sessionStorage, KEY_Q) || '';
  q.addEventListener('input', filter);
  if (q.value) filter();
  document.addEventListener('keydown', function (e) {
    if ((e.key === '/' || (e.key === 'k' && (e.metaKey || e.ctrlKey))) && document.activeElement !== q && !/input|textarea/i.test(document.activeElement.tagName)) {
      e.preventDefault(); q.focus(); q.select();
    }
    if (e.key === 'Escape' && document.body.classList.contains('menu')) document.body.classList.remove('menu');
  });

  /* ---- lightweight C++ syntax highlighting ---- */
  var CPP_RE = /(\/\/[^\n]*|\/\*[\s\S]*?\*\/)|("(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*')|(^\s*#\s*[a-z]+[^\n]*)|\b(alignas|auto|bool|break|case|catch|char|class|const|constexpr|continue|default|delete|do|double|else|enum|explicit|false|float|for|if|inline|int|long|mutable|namespace|new|noexcept|nullptr|operator|override|private|protected|public|return|short|signed|sizeof|static|struct|switch|template|this|throw|true|try|typename|unsigned|using|virtual|void|while)\b|\b(size_t|uint8_t|uint16_t|uint32_t|uint64_t|int8_t|int16_t|int32_t|int64_t|Buffer|StereoBuffer|Note|Melody|Track|Arrangement|Instrument|ModeledInstrument|SampledInstrument|TimbreRecipe|RenderOptions|ConvertOptions|ConvertResult|Format|Metadata|SoundFont|MidiMusic|Composer|Singer|Ensemble|VoiceProfile|Chain|Mixer|Effect|Recipe|Layered|std)\b|\b(\d+(?:\.\d+)?(?:[eE][+-]?\d+)?[fFuUlL]*|0x[0-9a-fA-F]+)\b/gm;
  function highlightCpp(raw) {
    if (/[┌┐└┘├┤─│►]/.test(raw)) return esc(raw); // leave ASCII architecture diagrams untouched
    var out = '', last = 0, m;
    CPP_RE.lastIndex = 0;
    while ((m = CPP_RE.exec(raw)) !== null) {
      if (m.index > last) out += esc(raw.slice(last, m.index));
      var cls = m[1] ? 'tok-com' : m[2] ? 'tok-str' : m[3] ? 'tok-pp' : m[4] ? 'tok-kw' : m[5] ? 'tok-ty' : 'tok-num';
      out += '<span class="' + cls + '">' + esc(m[0]) + '</span>';
      last = CPP_RE.lastIndex;
    }
    if (last < raw.length) out += esc(raw.slice(last));
    return out;
  }

  /* ---- page helpers: heading anchors, syntax highlighting, copy buttons, on-this-page ---- */
  var content = document.querySelector('.content');
  content && content.querySelectorAll('h2, h3, h4').forEach(function (h) {
    if (h.closest('.showcase')) return;
    if (!h.id) h.id = h.textContent.toLowerCase().replace(/[^a-z0-9]+/g, '-').replace(/^-|-$/g, '');
    var a = document.createElement('a'); a.className = 'anchor'; a.href = '#' + h.id; a.textContent = '#'; a.setAttribute('aria-label', 'Link to this section');
    h.insertBefore(a, h.firstChild);
  });
  content && content.querySelectorAll('pre').forEach(function (pre) {
    var codeEl = pre.querySelector('code');
    if (codeEl && !codeEl.querySelector('span')) {
      codeEl.innerHTML = highlightCpp(codeEl.textContent);
    }
    var b = document.createElement('button'); b.className = 'copy'; b.type = 'button'; b.textContent = 'Copy';
    b.addEventListener('click', function () {
      var text = codeEl ? codeEl.innerText : pre.innerText;
      (navigator.clipboard ? navigator.clipboard.writeText(text) : Promise.reject()).then(function () { b.textContent = 'Copied'; }, function () { b.textContent = 'Press Ctrl+C'; });
      setTimeout(function () { b.textContent = 'Copy'; }, 1400);
    });
    pre.appendChild(b);
  });
  var wide = content && content.classList.contains('wide');
  content && content.querySelectorAll('table').forEach(function (t) {
    var w = document.createElement('div'); w.className = 'tw'; t.parentNode.insertBefore(w, t); w.appendChild(t);
    if (t.querySelectorAll('thead th').length >= 6) wide = true;
  });
  if (wide && content) content.classList.add('wide');
  var toc = document.getElementById('toc');
  if (toc && content) {
    var hs = Array.prototype.filter.call(content.querySelectorAll('h2'), function (h) { return h.id; });
    if (hs.length > 1 && !wide) {
      var t = '<h5>On this page</h5>';
      hs.forEach(function (h) { t += '<a href="#' + h.id + '">' + esc(h.textContent.replace(/^#/, '')) + '</a>'; });
      toc.innerHTML = t;
      var links = toc.querySelectorAll('a');
      if ('IntersectionObserver' in window) {
        var io = new IntersectionObserver(function (es) {
          es.forEach(function (en) {
            if (en.isIntersecting) { links.forEach(function (l) { l.classList.toggle('act', l.getAttribute('href') === '#' + en.target.id); }); }
          });
        }, { rootMargin: '-70px 0px -70% 0px' });
        hs.forEach(function (h) { io.observe(h); });
      }
    } else toc.style.display = 'none';
  }

  /* ---- back to top ---- */
  var btt = document.createElement('button');
  btt.className = 'btt'; btt.type = 'button'; btt.textContent = '↑ Top'; btt.setAttribute('aria-label', 'Back to top');
  btt.addEventListener('click', function () { window.scrollTo({ top: 0, behavior: 'smooth' }); });
  document.body.appendChild(btt);
  window.addEventListener('scroll', function () { btt.classList.toggle('show', window.scrollY > 520); }, { passive: true });

  /* ---- showcases ---- */
  document.querySelectorAll('.showcase[data-yt]').forEach(function (el) {
    var id = el.getAttribute('data-yt').trim(), start = parseInt(el.getAttribute('data-start'), 10);
    if (!/^[A-Za-z0-9_-]{6,20}$/.test(id)) return;
    var src = 'https://www.youtube-nocookie.com/embed/' + id + '?rel=0' + (start > 0 ? '&start=' + start : '');
    var box = document.createElement('div'); box.className = 'video';
    var f = document.createElement('iframe');
    f.src = src; f.loading = 'lazy'; f.title = (el.querySelector('h3') || {}).textContent || 'YouTube video';
    f.allow = 'accelerometer; autoplay; clipboard-write; encrypted-media; gyroscope; picture-in-picture; web-share';
    f.referrerPolicy = 'strict-origin-when-cross-origin'; f.setAttribute('allowfullscreen', '');
    box.appendChild(f); el.insertBefore(box, el.firstChild);
    var info = el.querySelector('.info');
    if (info && !info.querySelector('.watch')) {
      var a = document.createElement('p'); a.className = 'watch';
      a.innerHTML = '<a href="https://www.youtube.com/watch?v=' + id + '" target="_blank" rel="noopener">Watch on YouTube ↗</a>';
      info.appendChild(a);
    }
  });
  document.querySelectorAll('.showcase-grid').forEach(function (g) {
    var cards = Array.prototype.slice.call(g.querySelectorAll('.showcase'));
    if (!cards.length) { var p = document.createElement('p'); p.className = 'showcase-empty'; p.textContent = 'Videos coming soon.'; g.parentNode.insertBefore(p, g.nextSibling); g.style.display = 'none'; return; }
    var tags = {};
    cards.forEach(function (c) {
      var mine = [];
      c.querySelectorAll('.tags span').forEach(function (t) { var k = t.textContent.trim().toLowerCase(); if (k) { mine.push(k); tags[k] = (tags[k] || 0) + 1; t.setAttribute('data-tag', slug(k)); } });
      c.setAttribute('data-tags', '|' + mine.join('|') + '|');
    });
    var names = Object.keys(tags).sort();
    if (names.length < 2) return;
    var bar = document.createElement('div'); bar.className = 'filters';
    function chip(label, key) {
      var b = document.createElement('button'); b.type = 'button'; b.textContent = label; b.setAttribute('data-k', key); if (key) b.setAttribute('data-tag', slug(key));
      if (key === '') b.className = 'on';
      b.addEventListener('click', function () {
        bar.querySelectorAll('button').forEach(function (x) { x.classList.toggle('on', x === b); });
        cards.forEach(function (c) { c.style.display = (!key || c.getAttribute('data-tags').indexOf('|' + key + '|') >= 0) ? '' : 'none'; });
      });
      bar.appendChild(b);
    }
    chip('All', '');
    names.forEach(function (n) { chip(n, n); });
    g.parentNode.insertBefore(bar, g);
  });
  document.addEventListener('click', function (e) { if (e.target.closest('nav.side a')) document.body.classList.remove('menu'); });
})();
