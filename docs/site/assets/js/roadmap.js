(function () {
  const canvas = document.getElementById('bucket');
  const status = document.getElementById('bucket-status');
  if (!canvas || !canvas.getContext) return;
  const ctx = canvas.getContext('2d');
  const W = canvas.width, H = canvas.height, BX = 10, BY = 8;
  const bw = W / BX, bh = H / BY, total = BX * BY;
  const reduce = window.matchMedia('(prefers-reduced-motion: reduce)').matches;

  function hexToRgb(s) {
    s = s.trim();
    if (s.startsWith('#')) {
      const n = s.length === 4 ? s.slice(1).split('').map(c => c + c).join('') : s.slice(1);
      return [parseInt(n.slice(0, 2), 16), parseInt(n.slice(2, 4), 16), parseInt(n.slice(4, 6), 16)];
    }
    const m = s.match(/\d+/g); return m ? m.slice(0, 3).map(Number) : [128, 128, 128];
  }
  function tokens() {
    const cs = getComputedStyle(document.documentElement);
    return { bg: hexToRgb(cs.getPropertyValue('--surface')), acc: hexToRgb(cs.getPropertyValue('--rm-accent')),
             warm: hexToRgb(cs.getPropertyValue('--warm')), ink: hexToRgb(cs.getPropertyValue('--muted')) };
  }

  // A tiny ray tracer: two spheres on a ground plane, one key light, soft-ish shadow.
  function renderImage(t) {
    const img = ctx.createImageData(W, H), d = img.data;
    const L = norm([-0.55, 0.75, -0.45]);
    const spheres = [{ c: [-0.55, 0.0, 3.2], r: 1.0, col: t.acc }, { c: [1.05, -0.45, 2.7], r: 0.55, col: t.warm }];
    const groundY = -1.0;
    for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
      const u = (x - W / 2) / H * 1.9, v = -(y - H / 2) / H * 1.9;
      const dir = norm([u, v + 0.05, 1.4]);
      let hit = trace([0, 0.25, -0.6], dir, spheres, groundY);
      let c;
      if (!hit) {
        const k = Math.max(0, Math.min(1, 0.5 + v * 0.6));
        c = mix(t.bg, t.ink, 0.06 + 0.08 * k);
      } else {
        const sh = trace(add(hit.p, mul(hit.n, 1e-3)), L, spheres, groundY - 10) ? 0.35 : 1.0;
        const diff = Math.max(0, dot(hit.n, L)) * sh;
        if (hit.ground) {
          const chk = ((Math.floor(hit.p[0] * 1.5) + Math.floor(hit.p[2] * 1.5)) & 1) ? 0.10 : 0.05;
          c = mix(t.bg, t.ink, chk + (1 - diff) * 0.22);
        } else {
          const h = norm(sub(L, dir));
          const spec = Math.pow(Math.max(0, dot(hit.n, h)), 48) * sh;
          const base = mix(t.bg, hit.col, 0.25 + 0.75 * diff);
          c = base.map(ch => Math.min(255, ch + spec * 230));
        }
      }
      const i = (y * W + x) * 4; d[i] = c[0]; d[i + 1] = c[1]; d[i + 2] = c[2]; d[i + 3] = 255;
    }
    return img;
  }
  function trace(o, dir, spheres, groundY) {
    let best = null, tmin = 1e9;
    for (const s of spheres) {
      const oc = sub(o, s.c), b = dot(oc, dir), c = dot(oc, oc) - s.r * s.r, disc = b * b - c;
      if (disc > 0) { const tt = -b - Math.sqrt(disc); if (tt > 1e-4 && tt < tmin) { tmin = tt; const p = add(o, mul(dir, tt)); best = { p, n: norm(sub(p, s.c)), col: s.col }; } }
    }
    if (dir[1] < -1e-4) { const tt = (groundY - o[1]) / dir[1]; if (tt > 1e-4 && tt < tmin) { tmin = tt; best = { p: add(o, mul(dir, tt)), n: [0, 1, 0], ground: true }; } }
    return best;
  }
  function dot(a, b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
  function add(a, b) { return [a[0] + b[0], a[1] + b[1], a[2] + b[2]]; }
  function sub(a, b) { return [a[0] - b[0], a[1] - b[1], a[2] - b[2]]; }
  function mul(a, s) { return [a[0] * s, a[1] * s, a[2] * s]; }
  function norm(a) { const l = Math.hypot(a[0], a[1], a[2]) || 1; return [a[0] / l, a[1] / l, a[2] / l]; }
  function mix(a, b, k) { return [a[0] + (b[0] - a[0]) * k, a[1] + (b[1] - a[1]) * k, a[2] + (b[2] - a[2]) * k]; }

  let full = null, timer = null;
  function draw() {
    const t = tokens();
    full = renderImage(t);
    if (timer) clearInterval(timer);
    // Resting frame: the finished image, faded, so the canvas is never empty.
    ctx.putImageData(full, 0, 0);
    ctx.fillStyle = 'rgba(' + t.bg.join(',') + ',0.72)';
    ctx.fillRect(0, 0, W, H);
    if (reduce) { ctx.putImageData(full, 0, 0); status.textContent = 'bucket ' + total + ' / ' + total; return; }
    let k = 0;
    timer = setInterval(function () {
      const bx = k % BX, by = Math.floor(k / BX);
      ctx.putImageData(full, 0, 0, bx * bw, by * bh, bw, bh);
      k++;
      status.textContent = 'bucket ' + k + ' / ' + total;
      if (k < total) {
        const nx = k % BX, ny = Math.floor(k / BX);
        ctx.strokeStyle = 'rgba(' + t.acc.join(',') + ',0.9)';
        ctx.lineWidth = 2;
        ctx.strokeRect(nx * bw + 1, ny * bh + 1, bw - 2, bh - 2);
      } else { clearInterval(timer); timer = null; }
    }, 38);
  }
  draw();
  const mq = window.matchMedia('(prefers-color-scheme: dark)');
  if (mq.addEventListener) mq.addEventListener('change', draw);
  new MutationObserver(draw).observe(document.documentElement, { attributes: true, attributeFilter: ['data-theme'] });
})();
