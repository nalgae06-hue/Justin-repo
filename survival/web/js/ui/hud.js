// HUD: 생존 바, 시계, 목표, 상호작용 안내, 독백, 화면 효과
(function () {
  const G = window.G;
  const $ = (id) => document.getElementById(id);
  const H = (G.hud = {});
  let thoughtTimer = 0, hintTimer = 0;
  const bars = {};

  H.init = function () {
    document.querySelectorAll('.stat').forEach((el) => { bars[el.dataset.k] = { el, fill: el.querySelector('i') }; });
  };
  H.show = (v) => $('hud').classList.toggle('hidden', !v);
  H.objective = (text) => { $('objective-text').textContent = text; };
  H.prompt = function (html) {
    const el = $('prompt');
    if (html) { if (el.innerHTML !== html) el.innerHTML = html; el.classList.add('show'); }
    else el.classList.remove('show');
  };
  H.thought = function (text, dur) {
    const el = $('thought');
    el.textContent = text; el.classList.add('show');
    thoughtTimer = dur || 4;
  };
  H.hint = function (html, dur) {
    const el = $('hint'); el.innerHTML = html; el.classList.add('show'); hintTimer = dur || 10;
  };
  H.flashDamage = function () {
    const el = $('damage-vignette');
    el.style.opacity = 1; setTimeout(() => (el.style.opacity = ''), 350);
  };

  let lastFilter = '', lastClock = '', lastLow = null;
  H.update = function (dt, stats, env) {
    if (thoughtTimer > 0) { thoughtTimer -= dt; if (thoughtTimer <= 0) $('thought').classList.remove('show'); }
    if (hintTimer > 0) { hintTimer -= dt; if (hintTimer <= 0) $('hint').classList.remove('show'); }
    // DOM 쓰기는 값이 바뀔 때만 (매 프레임 레이아웃 재계산 방지)
    for (const k in bars) {
      const b = bars[k], w = stats[k].toFixed(1), low = stats[k] < 20;
      if (b.w !== w) { b.fill.style.width = w + '%'; b.w = w; }
      if (b.low !== low) { b.el.classList.toggle('low', low); b.low = low; }
    }
    const clock = env.time.day + '|' + env.clockString();
    if (clock !== lastClock) {
      lastClock = clock;
      $('day-label').textContent = env.time.day + '일차';
      $('time-label').textContent = env.clockString();
    }
    // 쇠약할수록 색이 빠지고, 체력이 낮으면 붉은 테두리
    const weak = Math.min(stats.health, stats.thirst * 2 + 20, stats.hunger * 2 + 30) / 100;
    const sat = G.clamp(0.35 + weak * 0.65, 0.35, 1).toFixed(2);
    const f = sat < 0.99 ? `saturate(${sat})` : '';
    if (f !== lastFilter) { G.renderer.domElement.style.filter = f; lastFilter = f; }
    const low = stats.health < 30;
    if (low !== lastLow) { $('damage-vignette').classList.toggle('low', low); lastLow = low; }
  };
})();
