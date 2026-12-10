// 진입점: 렌더러/씬 구성, 게임 상태 관리, 메인 루프
(function () {
  const G = window.G;
  const $ = (id) => document.getElementById(id);
  const STATE = { LOADING: 0, MENU: 1, CUTSCENE: 2, PLAYING: 3, PAUSED: 4, DEAD: 5 };
  let state = STATE.LOADING;

  function setLoading(p, text) {
    $('loading-fill').style.width = p + '%';
    if (text) $('loading-text').textContent = text;
    return new Promise((r) => setTimeout(r, 30));
  }

  async function boot() {
    // ---------- 렌더러 ----------
    const renderer = new THREE.WebGLRenderer({ antialias: true, powerPreference: 'high-performance' });
    renderer.setPixelRatio(Math.min(window.devicePixelRatio, 1.5));
    renderer.setSize(window.innerWidth, window.innerHeight);
    renderer.toneMapping = THREE.ACESFilmicToneMapping;
    renderer.toneMappingExposure = 0.65;
    renderer.shadowMap.enabled = true;
    renderer.shadowMap.type = THREE.PCFSoftShadowMap;
    $('game-root').appendChild(renderer.domElement);
    G.renderer = renderer;

    const scene = new THREE.Scene();
    const camera = new THREE.PerspectiveCamera(68, window.innerWidth / window.innerHeight, 0.1, 9000);
    G.scene = scene; G.camera = camera;
    window.addEventListener('resize', () => {
      camera.aspect = window.innerWidth / window.innerHeight; camera.updateProjectionMatrix();
      renderer.setSize(window.innerWidth, window.innerHeight);
    });

    G.hud.init();

    // ---------- 월드 ----------
    await setLoading(10, '텍스처를 만드는 중...');
    const tex = { detail: G.tex.detail(), frond: G.tex.palmFrond(), leaf: G.tex.leafCluster(), grass: G.tex.grass(), bark: G.tex.bark(), dot: G.tex.softDot() };

    await setLoading(30, '섬을 생성하는 중...');
    G.terrain.build(scene, tex.detail);

    // 시작 지점: 동쪽 해변 (일출을 바라보도록)
    const spawnAngle = 0.12;
    const out = new THREE.Vector3(Math.cos(spawnAngle), 0, Math.sin(spawnAngle));
    const side = new THREE.Vector3(-out.z, 0, out.x);
    const B = G.terrain.findShore(spawnAngle, 0.6);
    const spawn = B.clone().addScaledVector(out, -7);

    await setLoading(55, '숲을 키우는 중...');
    G.vegetation.build(scene, tex, { x: spawn.x, z: spawn.z, out });

    await setLoading(75, '바다를 채우는 중...');
    const sky = G.Sky();
    const water = G.Water();
    scene.add(water.mesh);
    const env = G.Environment(renderer, scene, sky, water);
    G.env = env;

    await setLoading(85, '잔해를 흩뿌리는 중...');
    const wreck = G.props.buildWreck(scene, B, out, side, tex);
    const coconuts = G.props.buildCoconuts(scene, G.vegetation.palmTops, G.rng(404));

    // ---------- 게임 시스템 ----------
    const player = G.Player(camera, renderer.domElement);
    const stats = G.Survival();
    const inter = G.Interaction(player, camera);
    const cut = G.Cutscene(camera);
    G.player = player; G.stats = stats;

    coconuts.forEach((m) => inter.add({
      pos: m.position, mesh: m, label: '코코넛 줍기', range: 1.6,
      use() {
        stats.hunger = Math.min(100, stats.hunger + 12); stats.thirst = Math.min(100, stats.thirst + 9);
        G.audio.pickup();
        G.hud.thought(['돌에 내리쳐 깨뜨렸다. 미지근한 즙이 목을 적신다.', '딱딱한 과육을 이로 긁어냈다.', '코코넛 하나. 오늘은 이걸로 버틴다.'][Math.floor(Math.random() * 3)], 3.5);
        return true;
      },
    }));
    let suitcaseOpened = false;
    inter.add({
      pos: wreck.suitcase.position, label: '여행 가방 뒤지기', range: 1.8,
      use() {
        suitcaseOpened = true;
        stats.thirst = Math.min(100, stats.thirst + 35);
        G.audio.pickup();
        G.hud.thought('누군가의 가방. 생수 한 병... 미안합니다. 남김없이 마셨다.', 5);
        G.hud.objective('섬을 살펴보고 생존 수단을 찾아라');
        return true;
      },
    });
    const seaPos = new THREE.Vector3();
    inter.add({
      wide: true, range: 1.0, label: '바닷물 마시기',
      dynamicPos: () => seaPos.set(player.pos.x, player.pos.y - 1.2, player.pos.z),
      available: () => player.wading || player.swimming,
      use() {
        stats.thirst = Math.max(0, stats.thirst - 8);
        stats.health = Math.max(1, stats.health - 2);
        G.hud.thought('짜다. 마실수록 목이 더 타들어간다. 바보 같은 짓이다.', 4);
        return false;
      },
    });

    let boundaryCD = 0;
    player.events.onBoundary = () => {
      if (boundaryCD > 0) return; boundaryCD = 8;
      G.hud.thought('더 나가는 건 자살 행위다. 해류가 너무 강하다.', 4);
    };
    player.events.onLand = (v) => {
      const dmg = (v - 11) * 6;
      stats.damage(dmg, '추락');
      if (dmg > 8) G.hud.thought('발목이... 젠장.', 3);
    };

    // ---------- 상태 전환 ----------
    const menuCam = { a: 0.6 };
    function toMenu() {
      state = STATE.MENU;
      env.setHours(17.4); env.time.running = false;
      $('menu').classList.remove('hidden');
      $('loading').classList.add('done');
    }

    function startNewGame() {
      G.audio.init(); G.audio.resume();
      $('menu').classList.add('hidden');
      state = STATE.CUTSCENE;
      env.setHours(6.05); env.time.running = true;
      const shots = G.story.opening({ B, out, side, spawn, cut });
      cut.play(shots, beginPlay);
    }

    function beginPlay() {
      state = STATE.PLAYING;
      player.place(spawn.x, spawn.z, out);
      G.audio.setAmbience(0.8, 0.5, 1);
      G.hud.show(true);
      G.story.afterOpening();
      showPause('깨어나다', '화면을 클릭하면 조작을 시작합니다.');
    }

    function showPause(title, text) {
      $('pause-title').textContent = title; $('pause-text').textContent = text;
      $('pause').classList.remove('hidden');
      player.enabled = false;
      if (state === STATE.PLAYING) state = STATE.PAUSED;
    }

    $('pause').addEventListener('click', () => {
      G.audio.resume();
      renderer.domElement.requestPointerLock();
    });
    document.addEventListener('pointerlockchange', () => {
      const locked = document.pointerLockElement === renderer.domElement;
      if (locked && (state === STATE.PAUSED || state === STATE.PLAYING)) {
        state = STATE.PLAYING; player.enabled = true; $('pause').classList.add('hidden');
      } else if (!locked && state === STATE.PLAYING) {
        showPause('일시정지', '화면을 클릭하면 계속합니다.');
      }
    });

    $('btn-new').addEventListener('click', startNewGame);
    $('btn-controls').addEventListener('click', () => $('controls-panel').classList.remove('hidden'));
    document.querySelector('#controls-panel .back').addEventListener('click', () => $('controls-panel').classList.add('hidden'));
    $('btn-restart').addEventListener('click', () => location.reload());
    window.addEventListener('keydown', (e) => {
      if (state === STATE.CUTSCENE && (e.code === 'Enter' || e.code === 'Space' || e.code === 'Escape')) cut.requestSkip();
    });

    function die() {
      state = STATE.DEAD;
      player.enabled = false;
      document.exitPointerLock();
      G.hud.show(false);
      env.time.running = false;
      $('death-text').textContent = `사인: ${stats.cause}  ·  생존 기간: ${env.time.day}일 ${env.clockString()}`;
      $('death').classList.remove('hidden');
      G.audio.setAmbience(0.3, 0.2, 2);
    }

    // ---------- 루프 ----------
    const clock = new THREE.Clock();
    let elapsed = 0, hbTimer = 0, audioTimer = 0;
    const focus = new THREE.Vector3();

    // 적응형 해상도: 2초 평균 프레임 시간을 보고 렌더 해상도를 조절 (저사양에서도 끊기지 않게)
    const maxPR = Math.min(window.devicePixelRatio, 1.5);
    let pr = maxPR, perfAcc = 0, perfFrames = 0;
    function adaptResolution(rawDt) {
      perfAcc += rawDt; perfFrames++;
      if (perfAcc < 2) return;
      const avg = perfAcc / perfFrames;
      perfAcc = 0; perfFrames = 0;
      let next = pr;
      if (avg > 1 / 40 && pr > 0.6) next = Math.max(0.6, pr - 0.15);      // 40fps 미만 → 낮춤
      else if (avg < 1 / 58 && pr < maxPR) next = Math.min(maxPR, pr + 0.1); // 여유 있으면 올림
      if (next !== pr) { pr = next; renderer.setPixelRatio(pr); }
    }

    function frame() {
      requestAnimationFrame(frame);
      const rawDt = clock.getDelta();
      if (!document.hidden) adaptResolution(rawDt);
      step(Math.min(rawDt, 0.05));
      renderer.render(scene, camera);
    }

    // 게임 로직 한 스텝 (렌더와 분리 → 자가 테스트에서 고정 간격으로 돌릴 수 있음)
    function step(dt) {
      elapsed += dt;
      G.windUniform.value = elapsed;

      if (state === STATE.MENU) {
        menuCam.a += dt * 0.025;
        camera.position.set(Math.cos(menuCam.a) * 430, 55, Math.sin(menuCam.a) * 430);
        camera.lookAt(0, 18, 0);
      } else if (state === STATE.CUTSCENE) {
        cut.update(dt);
      } else if (state === STATE.PLAYING) {
        player.update(dt, stats, elapsed);
        stats.update(dt, player, env);
        inter.update();
        G.hud.update(dt, stats, env);
        if (boundaryCD > 0) boundaryCD -= dt;
        // 파도 소리: 해안에 가까울수록 크게 (오디오 자동화 이벤트가 쌓이지 않게 0.25초마다만 갱신)
        audioTimer -= dt;
        if (audioTimer <= 0) {
          audioTimer = 0.25;
          const gh = G.terrain.heightAt(player.pos.x, player.pos.z);
          G.audio.setAmbience(G.clamp(1 - (gh - 1) / 30, 0.12, 1), 0.4 + G.clamp(gh / 60, 0, 0.6), 1.5);
        }
        if (stats.health < 30) {
          hbTimer -= dt;
          if (hbTimer <= 0) { hbTimer = 0.6 + stats.health / 40; G.audio.heartbeat(0.5); }
        }
        if (stats.dead) die();
      } else if (state === STATE.PAUSED) {
        player.update(0, stats, elapsed);
        G.hud.update(0, stats, env);
      }

      const frozen = state === STATE.PAUSED || state === STATE.MENU;
      focus.copy(camera.position);
      env.update(frozen ? 0 : dt, focus, elapsed);
      water.update(camera, elapsed);
      if (state !== STATE.PAUSED) G.props.update(dt, elapsed);
    }

    // #selftest : 컷신 전체 → 플레이 20초를 1/30초 간격으로 시뮬레이션하고 결과를 콘솔에 남김
    function selfTest() {
      const log = (m) => console.log('[SELFTEST] ' + m);
      const errors = [];
      window.addEventListener('error', (e) => errors.push(e.message));
      try {
        startNewGame();
        let t = 0;
        while (state === STATE.CUTSCENE && t < 120) { step(1 / 30); t += 1 / 30; }
        log(`컷신 종료: ${t.toFixed(1)}초, 상태=${state}, 시각=${env.clockString()}`);
        state = STATE.PLAYING; player.enabled = true;
        player.yaw += Math.PI; // 바다 반대(내륙) 방향
        const start = player.pos.clone();
        player.keys.KeyW = true; player.keys.ShiftLeft = true;
        for (let i = 0; i < 600; i++) { step(1 / 30); if (i === 300) player.yaw += 1.2; }
        player.keys = {};
        log(`이동 거리 ${player.pos.distanceTo(start).toFixed(1)}m, 지면 위 눈높이 ${(player.pos.y - G.terrain.heightAt(player.pos.x, player.pos.z)).toFixed(2)}m`);
        log(`체력 ${stats.health.toFixed(1)} 허기 ${stats.hunger.toFixed(1)} 갈증 ${stats.thirst.toFixed(1)} 기력 ${stats.stamina.toFixed(1)} 시각 ${env.clockString()}`);
        // 상호작용: 가방 앞으로 이동해서 E
        const sp = wreck.suitcase.position;
        player.pos.set(sp.x + 1.2, G.terrain.heightAt(sp.x + 1.2, sp.z) + player.eye, sp.z);
        player.yaw = Math.atan2(1.2, 0); player.pitch = -0.6;
        step(1 / 30);
        const before = stats.thirst;
        player.keys.KeyE = true; step(1 / 30); player.keys.KeyE = false; step(1 / 30);
        log(`가방 상호작용: 갈증 ${before.toFixed(1)} → ${stats.thirst.toFixed(1)}`);
        // 긴 시간 경과: 2게임일 동안 수치/낮밤 순환
        for (let i = 0; i < 2 * 24 * 50; i++) step(1);
        log(`2일 경과 → ${env.time.day}일차 ${env.clockString()}, 사망=${stats.dead}(${stats.cause}), 상태=${state}`);
      } catch (e) { errors.push(e.stack || e.message); }
      log(errors.length ? '오류: ' + errors.join(' | ') : '오류 없음');
    }

    await setLoading(100, '준비 완료');
    toMenu();
    // 개발용: index.html#dev=9 → 메뉴/컷신 생략, 9시에 바로 시작
    const dev = location.hash.match(/dev=?([\d.]*)/);
    if (dev) {
      $('menu').classList.add('hidden');
      G.audio.init();
      env.setHours(parseFloat(dev[1]) || 9); env.time.running = true;
      beginPlay();
      const yaw = location.hash.match(/yaw=([-\d.]+)/);
      if (yaw) { player.yaw += parseFloat(yaw[1]); $('pause').classList.add('hidden'); }
      // #dev=9&run : 포인터 잠금 없이 플레이 루프를 돌림 (자동 테스트용, W 키 입력 흉내)
      if (/run/.test(location.hash)) {
        $('pause').classList.add('hidden');
        state = STATE.PLAYING; player.enabled = true; player.keys.KeyW = true; player.keys.ShiftLeft = true;
      }
    }
    // #cut : 메뉴를 건너뛰고 바로 오프닝 컷신 재생 (자동 테스트용)
    if (/cut/.test(location.hash)) startNewGame();
    if (/selftest/.test(location.hash)) selfTest();
    frame();
  }

  window.addEventListener('load', () => {
    boot().catch((err) => {
      console.error(err);
      $('loading-text').textContent = '오류: ' + err.message + ' (WebGL 지원 브라우저가 필요합니다)';
    });
  });
})();
