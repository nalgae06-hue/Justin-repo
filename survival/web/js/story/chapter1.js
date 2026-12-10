// 1장 — 추락. 오프닝 컷신 스크립트
(function () {
  const G = window.G;
  G.story = G.story || {};

  // ctx: { B(해변 기준점), out(바다 방향), side, spawn, cut(Cutscene), audio }
  G.story.opening = function (ctx) {
    const { B, out, side, spawn, cut } = ctx;
    const V = (x, y, z) => new THREE.Vector3(x, y, z);
    const from = (o, s, up) => B.clone().addScaledVector(out, o).addScaledVector(side, s).setY(up);
    const center = V(G.terrain.MOUNTAIN.x * 0.5, 25, G.terrain.MOUNTAIN.z * 0.5);
    const inland = out.clone().negate();
    let stopStorm = null;

    return [
      // 1. 암전 — 기내, 추락 직전
      {
        dur: 12.5, black: true,
        from: { pos: from(300, 0, 30), look: center }, to: { pos: from(300, 0, 30), look: center },
        events: [
          { t: 0.2, fn: () => { stopStorm = G.audio.storm(); G.audio.setAmbience(0, 0, 0.1); } },
          { t: 0.8, fn: () => cut.caption('11월 14일  ·  남태평양 상공 11,000m\n코랄 에어 719편', true) },
          { t: 4.6, fn: () => cut.caption(null, false) },
          { t: 11.2, always: true, fn: () => { if (stopStorm) stopStorm(); stopStorm = null; } },
          { t: 11.2, fn: () => { G.audio.impact(); document.getElementById('fade').style.background = '#fff'; } },
          { t: 11.35, always: true, fn: () => { document.getElementById('fade').style.background = '#000'; } },
        ],
        subs: [
          { t: 5.0, d: 2.8, who: '기장', text: '난디 컨트롤, 코랄 719. 전기 계통 전부 나갔다. 고도 유지 불가.' },
          { t: 7.9, d: 1.6, who: '기장', text: '메이데이, 메이데이, 메이데이...' },
          { t: 9.6, d: 1.6, who: '기장', text: '진우 씨, 머리 숙여요! 지금!' },
        ],
      },
      // 2. 정적, 그리고 파도
      {
        dur: 4, black: true,
        from: { pos: from(320, -40, 26), look: center }, to: { pos: from(320, -40, 26), look: center },
        events: [{ t: 1.5, always: true, fn: () => G.audio.setAmbience(0.8, 0.5, 2.5) }],
        subs: [{ t: 2.0, d: 2.0, who: null, text: '. . .' }],
      },
      // 3. 새벽 바다, 멀리 섬
      {
        dur: 10, fadeIn: 3.5,
        from: { pos: from(340, -60, 22), look: center }, to: { pos: from(230, -25, 14), look: center },
        subs: [
          { t: 3.5, d: 3.0, who: '진우', text: '...아직, 숨이 붙어 있다.' },
          { t: 6.8, d: 3.0, who: '진우', text: '얼마나 떠내려온 걸까.' },
        ],
      },
      // 4. 섬 상공 — 타이틀
      {
        dur: 11,
        from: { pos: from(120, 90, 85), look: center },
        to: { pos: from(70, 25, 40), look: B.clone().setY(2) },
        events: [
          { t: 0.6, fn: () => cut.title(true) },
          { t: 4.8, always: true, fn: () => cut.title(false) },
        ],
        subs: [
          { t: 6.0, d: 2.6, who: '진우', text: '지도에도 없는 섬.' },
          { t: 8.7, d: 2.3, who: '진우', text: '비행기는... 보이지 않는다.' },
        ],
      },
      // 5. 해변의 잔해
      {
        dur: 9,
        from: { pos: from(16, 14, 3.5), look: from(-2, 6, 1.0) },
        to: { pos: from(5, 4, 1.6), look: spawn.clone().setY(G.terrain.heightAt(spawn.x, spawn.z) + 0.3) },
        subs: [
          { t: 1.0, d: 3.2, who: '진우', text: '찢겨나간 동체 한 조각. 그리고 나.' },
          { t: 4.6, d: 3.6, who: '진우', text: '기장님... 다른 사람들은?' },
        ],
      },
      // 6. 1인칭으로 깨어남
      {
        dur: 7.5,
        from: { pos: spawn.clone().setY(G.terrain.heightAt(spawn.x, spawn.z) + 0.35), look: spawn.clone().addScaledVector(out, 2).setY(30) },
        to: { pos: spawn.clone().setY(G.terrain.heightAt(spawn.x, spawn.z) + 1.7), look: spawn.clone().addScaledVector(out, 20).setY(1.4) },
        roll: 0.5, fadeIn: 1.2,
        blinks: [[1.6, 0.6], [3.0, 0.9]],
        subs: [
          { t: 2.0, d: 2.6, who: '진우', text: '구조가 올 때까지 버텨야 한다.' },
          { t: 4.8, d: 2.6, who: '진우', text: '아니면... 내 발로 이곳을 벗어나야 한다.' },
        ],
      },
    ];
  };

  // 컷신 후 첫 플레이 목표/독백
  G.story.afterOpening = function () {
    G.hud.objective('마실 것을 찾아라');
    setTimeout(() => G.hud.thought('목이 탄다. 잔해 속에 뭐라도 남아 있을지 몰라.', 5), 1500);
    G.hud.hint('WASD 이동 · 마우스 시점<br>Shift 달리기 · Space 점프<br>E 상호작용 · ESC 일시정지', 14);
  };
})();
