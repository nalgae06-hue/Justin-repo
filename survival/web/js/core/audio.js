// 절차적 사운드 (파도, 바람, 폭풍, 충돌, 발소리) — 외부 음원 없음
(function () {
  const G = window.G;
  const A = (G.audio = { ready: false });
  let ctx, master, oceanGain, windGain, noiseBuf, brownBuf;

  function makeNoise(seconds, brown) {
    const len = ctx.sampleRate * seconds;
    const buf = ctx.createBuffer(1, len, ctx.sampleRate);
    const d = buf.getChannelData(0);
    let last = 0;
    for (let i = 0; i < len; i++) {
      const w = Math.random() * 2 - 1;
      if (brown) { last = (last + 0.02 * w) / 1.02; d[i] = last * 3.5; } else d[i] = w;
    }
    return buf;
  }
  function loopSrc(buf) {
    const s = ctx.createBufferSource();
    s.buffer = buf; s.loop = true; s.start();
    return s;
  }
  function lfo(freq, depth, target) {
    const o = ctx.createOscillator(), g = ctx.createGain();
    o.frequency.value = freq; g.gain.value = depth;
    o.connect(g); g.connect(target); o.start();
  }

  A.init = function () {
    if (A.ready) return;
    try { ctx = new (window.AudioContext || window.webkitAudioContext)(); } catch (e) { return; }
    master = ctx.createGain(); master.gain.value = 0.8; master.connect(ctx.destination);
    noiseBuf = makeNoise(4, false);
    brownBuf = makeNoise(6, true);

    // 파도: 갈색 잡음 + 저역통과 + 느린 진폭 변조
    const oSrc = loopSrc(brownBuf);
    const oLp = ctx.createBiquadFilter(); oLp.type = 'lowpass'; oLp.frequency.value = 600;
    const swell = ctx.createGain(); swell.gain.value = 0.55;
    lfo(0.09, 0.35, swell.gain);
    lfo(0.13, 250, oLp.frequency);
    oceanGain = ctx.createGain(); oceanGain.gain.value = 0;
    oSrc.connect(oLp); oLp.connect(swell); swell.connect(oceanGain); oceanGain.connect(master);

    // 바람
    const wSrc = loopSrc(noiseBuf);
    const wBp = ctx.createBiquadFilter(); wBp.type = 'bandpass'; wBp.frequency.value = 700; wBp.Q.value = 0.6;
    lfo(0.05, 300, wBp.frequency);
    windGain = ctx.createGain(); windGain.gain.value = 0;
    wSrc.connect(wBp); wBp.connect(windGain); windGain.connect(master);
    A.ready = true;
  };

  A.resume = function () { if (ctx && ctx.state === 'suspended') ctx.resume(); };

  A.setAmbience = function (ocean, wind, ramp) {
    if (!A.ready) return;
    const t = ctx.currentTime;
    oceanGain.gain.setTargetAtTime(ocean, t, ramp || 0.5);
    windGain.gain.setTargetAtTime(wind * 0.06, t, ramp || 0.5);
  };

  // 컷신: 기내 폭풍 + 엔진 굉음. stop 함수 반환
  A.storm = function () {
    if (!A.ready) return () => {};
    const out = ctx.createGain(); out.gain.value = 0; out.connect(master);
    out.gain.setTargetAtTime(0.9, ctx.currentTime, 1.5);
    const n = loopSrc(brownBuf);
    const lp = ctx.createBiquadFilter(); lp.type = 'lowpass'; lp.frequency.value = 220;
    const ng = ctx.createGain(); ng.gain.value = 1.2; lfo(0.7, 0.6, ng.gain);
    n.connect(lp); lp.connect(ng); ng.connect(out);
    const eng = ctx.createOscillator(); eng.type = 'sawtooth'; eng.frequency.value = 72;
    lfo(0.3, 6, eng.frequency);
    const elp = ctx.createBiquadFilter(); elp.type = 'lowpass'; elp.frequency.value = 300;
    const eg = ctx.createGain(); eg.gain.value = 0.07;
    eng.connect(elp); elp.connect(eg); eg.connect(out); eng.start();
    // 경보음
    const al = ctx.createOscillator(); al.type = 'square'; al.frequency.value = 880;
    const ag = ctx.createGain(); ag.gain.value = 0;
    const alp = ctx.createBiquadFilter(); alp.type = 'lowpass'; alp.frequency.value = 1800;
    al.connect(alp); alp.connect(ag); ag.connect(out); al.start();
    const t0 = ctx.currentTime + 4;
    for (let i = 0; i < 14; i++) {
      ag.gain.setValueAtTime(0.025, t0 + i * 0.6);
      ag.gain.setValueAtTime(0, t0 + i * 0.6 + 0.3);
    }
    return function stop() {
      const t = ctx.currentTime;
      out.gain.cancelScheduledValues(t);
      out.gain.setValueAtTime(out.gain.value, t);
      out.gain.linearRampToValueAtTime(0, t + 0.05);
      setTimeout(() => { try { n.stop(); eng.stop(); al.stop(); } catch (e) {} out.disconnect(); }, 300);
    };
  };

  A.impact = function () {
    if (!A.ready) return;
    const t = ctx.currentTime;
    const s = ctx.createBufferSource(); s.buffer = noiseBuf;
    const lp = ctx.createBiquadFilter(); lp.type = 'lowpass'; lp.frequency.setValueAtTime(3000, t);
    lp.frequency.exponentialRampToValueAtTime(80, t + 2.5);
    const g = ctx.createGain(); g.gain.setValueAtTime(1.4, t); g.gain.exponentialRampToValueAtTime(0.001, t + 3);
    s.connect(lp); lp.connect(g); g.connect(master); s.start(t); s.stop(t + 3.2);
    const o = ctx.createOscillator(); o.frequency.setValueAtTime(90, t); o.frequency.exponentialRampToValueAtTime(25, t + 1.5);
    const og = ctx.createGain(); og.gain.setValueAtTime(1.0, t); og.gain.exponentialRampToValueAtTime(0.001, t + 1.8);
    o.connect(og); og.connect(master); o.start(t); o.stop(t + 2);
    // 이명
    const r = ctx.createOscillator(); r.frequency.value = 4200;
    const rg = ctx.createGain(); rg.gain.setValueAtTime(0, t + 0.3); rg.gain.linearRampToValueAtTime(0.02, t + 0.8);
    rg.gain.linearRampToValueAtTime(0, t + 7);
    r.connect(rg); rg.connect(master); r.start(t); r.stop(t + 7.5);
  };

  A.footstep = function (surface, loud) {
    if (!A.ready) return;
    const t = ctx.currentTime;
    const s = ctx.createBufferSource(); s.buffer = noiseBuf;
    s.playbackRate.value = 0.8 + Math.random() * 0.4;
    const f = ctx.createBiquadFilter();
    f.type = 'bandpass';
    f.frequency.value = surface === 'sand' ? 1400 : surface === 'water' ? 600 : surface === 'rock' ? 2500 : 900;
    f.Q.value = surface === 'rock' ? 2 : 0.8;
    const g = ctx.createGain();
    const v = (surface === 'water' ? 0.25 : 0.12) * (loud ? 1.4 : 1);
    const dur = surface === 'water' ? 0.35 : surface === 'rock' ? 0.07 : 0.16;
    g.gain.setValueAtTime(0, t); g.gain.linearRampToValueAtTime(v, t + 0.015);
    g.gain.exponentialRampToValueAtTime(0.001, t + dur);
    s.connect(f); f.connect(g); g.connect(master);
    s.start(t, Math.random() * 3); s.stop(t + dur + 0.05);
  };

  A.pickup = function () {
    if (!A.ready) return;
    const t = ctx.currentTime;
    const s = ctx.createBufferSource(); s.buffer = noiseBuf;
    const f = ctx.createBiquadFilter(); f.type = 'bandpass'; f.frequency.value = 500; f.Q.value = 1.5;
    const g = ctx.createGain(); g.gain.setValueAtTime(0.3, t); g.gain.exponentialRampToValueAtTime(0.001, t + 0.4);
    s.connect(f); f.connect(g); g.connect(master); s.start(t); s.stop(t + 0.5);
  };

  A.heartbeat = function (vol) {
    if (!A.ready) return;
    const t = ctx.currentTime;
    for (const dt of [0, 0.22]) {
      const o = ctx.createOscillator(); o.frequency.setValueAtTime(60, t + dt);
      o.frequency.exponentialRampToValueAtTime(35, t + dt + 0.15);
      const g = ctx.createGain(); g.gain.setValueAtTime(vol * (dt ? 0.6 : 1), t + dt);
      g.gain.exponentialRampToValueAtTime(0.001, t + dt + 0.2);
      o.connect(g); g.connect(master); o.start(t + dt); o.stop(t + dt + 0.25);
    }
  };
})();
