// 컷신 엔진: 샷(카메라 이동) + 자막 + 캡션 + 페이드 + 레터박스 + 이벤트
(function () {
  const G = window.G;
  const $ = (id) => document.getElementById(id);

  // shot: { dur, from:{pos,look}, to:{pos,look}, ease, black, fadeIn, fadeOut, events:[{t, fn}], subs:[{t, d, who, text}] }
  G.Cutscene = function (camera) {
    let shots = null, idx = 0, t = 0, onDone = null, skipArmed = 0;
    const fired = new Set();
    const p = new THREE.Vector3(), l = new THREE.Vector3();
    const ease = (x) => x * x * (3 - 2 * x);

    function setFade(v) { $('fade').style.opacity = v; }
    function sub(who, text) {
      const el = $('subtitle');
      if (!text) { el.classList.remove('show'); return; }
      el.querySelector('.speaker').textContent = who ? '[' + who + ']' : '';
      el.querySelector('.line').textContent = text;
      el.classList.add('show');
    }

    const api = {
      active: false,
      play(list, done) {
        shots = list; idx = 0; t = 0; onDone = done; fired.clear(); api.active = true;
        $('letterbox').classList.add('on');
        sub(null);
      },
      caption(text, show) { const el = $('caption'); if (text) el.textContent = text; el.classList.toggle('show', !!show); },
      title(show) { $('title-card').classList.toggle('show', !!show); },
      requestSkip() {
        if (!api.active) return;
        if (skipArmed > 0) { api.finish(); return; }
        skipArmed = 3;
        $('skip-hint').textContent = '한 번 더 누르면 건너뜁니다';
        $('skip-hint').classList.add('show');
      },
      finish() {
        if (!api.active) return;
        // 남은 이벤트 중 'always' 표시된 것은 실행 (상태 일관성)
        for (let i = idx; i < shots.length; i++) for (const ev of shots[i].events || []) {
          const key = i + ':' + ev.t;
          if (ev.always && !fired.has(key)) { fired.add(key); ev.fn(); }
        }
        const last = shots[shots.length - 1];
        camera.position.copy(last.to.pos); camera.lookAt(last.to.look);
        end();
      },
      update(dt) {
        if (!api.active) return;
        if (skipArmed > 0) { skipArmed -= dt; if (skipArmed <= 0) $('skip-hint').classList.remove('show'); }
        const s = shots[idx];
        t += dt;
        const k = Math.min(t / s.dur, 1);
        const e = s.ease === 'linear' ? k : ease(k);
        if (s.from) {
          p.lerpVectors(s.from.pos, s.to.pos, e);
          l.lerpVectors(s.from.look, s.to.look, e);
          if (s.shake) { p.x += (Math.random() - 0.5) * s.shake; p.y += (Math.random() - 0.5) * s.shake; }
          camera.position.copy(p); camera.lookAt(l);
          if (s.roll) camera.rotateZ(s.roll * (1 - e));
        }
        // 페이드
        let f = s.black ? 1 : 0;
        if (s.fadeIn) f = Math.max(f, 1 - Math.min(t / s.fadeIn, 1));
        if (s.fadeOut) f = Math.max(f, 1 - Math.min((s.dur - t) / s.fadeOut, 1));
        if (s.blinks) for (const b of s.blinks) { // [시작, 길이]
          if (t > b[0] && t < b[0] + b[1]) f = Math.max(f, Math.sin(((t - b[0]) / b[1]) * Math.PI));
        }
        setFade(f);
        // 이벤트
        for (const ev of s.events || []) {
          const key = idx + ':' + ev.t;
          if (t >= ev.t && !fired.has(key)) { fired.add(key); ev.fn(); }
        }
        // 자막
        let cur = null;
        for (const sb of s.subs || []) if (t >= sb.t && t < sb.t + sb.d) cur = sb;
        sub(cur && cur.who, cur && cur.text);

        if (t >= s.dur) { idx++; t = 0; if (idx >= shots.length) end(); }
      },
    };

    function end() {
      api.active = false;
      sub(null); api.caption(null, false); api.title(false);
      $('letterbox').classList.remove('on');
      $('skip-hint').classList.remove('show');
      setFade(0);
      if (onDone) onDone();
    }
    return api;
  };
})();
