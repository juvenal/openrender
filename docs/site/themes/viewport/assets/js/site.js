/* Viewport theme: the Copy button on code blocks, the title search, the sidebar on narrow screens.
   Nothing here changes the text of a code block: Copy reads the block's textContent as it is. */
(function () {
  'use strict';
  var root = document.documentElement.getAttribute('data-root') || '';

  /* ---- Copy buttons ---- */
  function fileLabel(pre) {
    // "The script, <code>x.sh</code>:" before a block names its file.
    var p = pre.previousElementSibling;
    if (!p || p.tagName !== 'P') return '';
    var codes = p.querySelectorAll('code');
    if (!codes.length || !/:\s*$/.test(p.textContent)) return '';
    var name = codes[codes.length - 1].textContent;
    return /^[\w.\-]+\.\w+$/.test(name) ? name : '';
  }
  function copyText(text) {
    if (navigator.clipboard && window.isSecureContext) return navigator.clipboard.writeText(text);
    return new Promise(function (resolve, reject) {
      var ta = document.createElement('textarea');
      ta.value = text; ta.setAttribute('readonly', ''); ta.style.position = 'fixed'; ta.style.opacity = '0';
      document.body.appendChild(ta); ta.select();
      try { document.execCommand('copy') ? resolve() : reject(); } catch (e) { reject(e); }
      document.body.removeChild(ta);
    });
  }
  document.querySelectorAll('article pre, .start pre').forEach(function (pre) {
    var label = fileLabel(pre);
    var box = document.createElement('div'); box.className = 'codeblock';
    var bar = document.createElement('div'); bar.className = 'codebar';
    var name = document.createElement('span'); name.textContent = label;
    var btn = document.createElement('button'); btn.type = 'button'; btn.textContent = 'Copy';
    btn.setAttribute('aria-label', label ? 'Copy ' + label : 'Copy the code');
    var status = document.createElement('span'); status.className = 'sr-only'; status.setAttribute('aria-live', 'polite');
    btn.addEventListener('click', function () {
      copyText(pre.textContent).then(function () {
        btn.textContent = 'Copied'; status.textContent = 'Copied to the clipboard';
        setTimeout(function () { btn.textContent = 'Copy'; status.textContent = ''; }, 1600);
      }, function () { btn.textContent = 'Select and copy'; });
    });
    bar.appendChild(name); bar.appendChild(btn); bar.appendChild(status);
    pre.parentNode.insertBefore(box, pre); box.appendChild(bar); box.appendChild(pre);
  });

  /* ---- Sidebar: closed by default on narrow screens ---- */
  var side = document.querySelector('details.side');
  if (side && window.matchMedia('(max-width: 860px)').matches) side.open = false;

  /* ---- Search page titles ---- */
  var input = document.getElementById('site-search');
  var list = document.getElementById('site-search-results');
  var pages = window.VIEWPORT_PAGES || [];
  if (!input || !list) return;
  var hits = [], active = -1;

  function norm(s) { return s.toLowerCase().normalize('NFD').replace(/[̀-ͯ]/g, ''); }
  function render() {
    var q = norm(input.value.trim());
    list.innerHTML = ''; active = -1;
    if (!q) { list.hidden = true; input.setAttribute('aria-expanded', 'false'); return; }
    var words = q.split(/\s+/);
    hits = pages.filter(function (p) {
      var hay = norm(p.t + ' ' + p.g);
      return words.every(function (w) { return hay.indexOf(w) >= 0; });
    }).slice(0, 12);
    if (!hits.length) {
      var li = document.createElement('li'); li.className = 'empty'; li.textContent = 'No page title matches';
      list.appendChild(li);
    }
    hits.forEach(function (p, i) {
      var li = document.createElement('li'); li.setAttribute('role', 'option'); li.id = 'sr-' + i;
      li.setAttribute('aria-selected', 'false');
      var a = document.createElement('a'); a.href = root + p.u; a.tabIndex = -1;
      a.textContent = p.t;
      var g = document.createElement('small'); g.textContent = p.g; a.appendChild(g);
      li.appendChild(a); list.appendChild(li);
    });
    list.hidden = false; input.setAttribute('aria-expanded', 'true');
  }
  function select(i) {
    var opts = list.querySelectorAll('[role="option"]');
    if (!opts.length) return;
    active = (i + opts.length) % opts.length;
    opts.forEach(function (o, k) { o.setAttribute('aria-selected', k === active ? 'true' : 'false'); });
    input.setAttribute('aria-activedescendant', opts[active].id);
    opts[active].scrollIntoView({ block: 'nearest' });
  }
  input.addEventListener('input', render);
  input.addEventListener('keydown', function (e) {
    if (e.key === 'ArrowDown') { e.preventDefault(); select(active + 1); }
    else if (e.key === 'ArrowUp') { e.preventDefault(); select(active - 1); }
    else if (e.key === 'Enter') {
      var p = hits[active >= 0 ? active : 0];
      if (p) { e.preventDefault(); window.location.href = root + p.u; }
    } else if (e.key === 'Escape') { input.value = ''; render(); }
  });
  document.addEventListener('click', function (e) {
    if (!e.target.closest('.search')) { list.hidden = true; input.setAttribute('aria-expanded', 'false'); }
  });
  document.addEventListener('keydown', function (e) {
    var t = e.target.tagName;
    if (e.key === '/' && t !== 'INPUT' && t !== 'TEXTAREA' && !e.metaKey && !e.ctrlKey) { e.preventDefault(); input.focus(); }
  });
})();
