// 낮/밤 주기, 태양·달 조명, 안개, 환경맵(PBR 반사), 노출
(function () {
  const G = window.G;

  G.Environment = function (renderer, scene, sky, water) {
    const time = { hours: 17.6, day: 1, speed: 1 / 50, running: false }; // 게임 1시간 = 실제 50초

    const sun = new THREE.DirectionalLight(0xffffff, 3);
    sun.castShadow = true;
    sun.shadow.mapSize.set(2048, 2048);
    const sc = sun.shadow.camera;
    sc.left = -70; sc.right = 70; sc.top = 70; sc.bottom = -70; sc.near = 1; sc.far = 600;
    sun.shadow.bias = -0.0004;
    sun.shadow.normalBias = 0.06;
    scene.add(sun, sun.target);

    const hemi = new THREE.HemisphereLight(0xbdd5ff, 0x8a7a5a, 0.4);
    scene.add(hemi);

    scene.fog = new THREE.FogExp2(0x9fb8cc, 0.0011);
    scene.add(sky.mesh);

    const envScene = new THREE.Scene();
    envScene.add(sky.envMesh);
    const pmrem = new THREE.PMREMGenerator(renderer);
    let envRT = null, envDirty = true;
    const envSunDir = new THREE.Vector3(0, -2, 0); // 마지막으로 환경맵을 구운 태양 방향
    const texel = 140 / 2048; // 그림자 텍셀 크기 (흔들림 방지용 스냅)
    const lightRot = new THREE.Matrix4(), lightRotInv = new THREE.Matrix4();
    const origin = new THREE.Vector3(), snapV = new THREE.Vector3();

    const sunDir = new THREE.Vector3(), moonDir = new THREE.Vector3();
    const tmpC = new THREE.Color(), warm = new THREE.Color(1.0, 0.62, 0.35), white = new THREE.Color(1.0, 0.96, 0.9);
    const moonC = new THREE.Color(0.55, 0.65, 0.9);

    function computeSun() {
      const a = ((time.hours - 6) / 12) * Math.PI;
      sunDir.set(Math.cos(a), Math.sin(a) * 0.95, 0.32).normalize();
      moonDir.copy(sunDir).negate(); moonDir.z = 0.25; moonDir.normalize();
    }

    function refreshEnv() {
      if (envRT) envRT.dispose();
      envRT = pmrem.fromScene(envScene, 0, 1, 10000);
      scene.environment = envRT.texture;
    }

    const api = {
      time, sun, sunDir,
      setHours(h) { time.hours = h; computeSun(); envDirty = true; },
      clockString() {
        const h = Math.floor(time.hours) % 24, m = Math.floor((time.hours % 1) * 60);
        return String(h).padStart(2, '0') + ':' + String(m).padStart(2, '0');
      },
      dayFactor() { return G.smoothstep(-0.15, 0.2, sunDir.y); },
      update(dt, focus, t) {
        if (time.running) {
          time.hours += dt * time.speed;
          if (time.hours >= 24) { time.hours -= 24; time.day++; }
        }
        computeSun();
        sky.uniforms.uSunDir.value.copy(sunDir);
        sky.uniforms.uMoonDir.value.copy(moonDir);
        sky.uniforms.uTime.value = t;
        water.uniforms.uSunDir.value.copy(sunDir);

        const day = G.smoothstep(-0.12, 0.2, sunDir.y);
        const golden = 1 - G.smoothstep(0.05, 0.45, sunDir.y);
        const isMoon = sunDir.y < -0.05;
        const lightDir = isMoon ? moonDir : sunDir;
        // 그림자 카메라를 라이트 공간 텍셀 격자에 맞춰 이동 → 걸을 때 그림자 가장자리가 지글거리지 않음
        lightRot.lookAt(origin, lightDir, THREE.Object3D.DEFAULT_UP);
        lightRotInv.copy(lightRot).invert();
        snapV.copy(focus).applyMatrix4(lightRotInv);
        snapV.x = Math.round(snapV.x / texel) * texel;
        snapV.y = Math.round(snapV.y / texel) * texel;
        snapV.applyMatrix4(lightRot);
        sun.position.copy(snapV).addScaledVector(lightDir, 250);
        sun.target.position.copy(snapV);
        if (isMoon) {
          sun.color.copy(moonC);
          sun.intensity = 0.35 * G.smoothstep(-0.05, -0.25, sunDir.y);
        } else {
          sun.color.copy(white).lerp(warm, golden);
          sun.intensity = 3.2 * G.smoothstep(-0.04, 0.12, sunDir.y);
        }
        hemi.intensity = 0.05 + 0.35 * day;

        G.skyHorizonColor(sunDir.y, tmpC);
        scene.fog.color.copy(tmpC);
        scene.fog.density = G.lerp(0.0022, 0.0008, day);
        water.uniforms.uFogColor.value.copy(tmpC);
        water.uniforms.uFogDensity.value = scene.fog.density;

        renderer.toneMappingExposure = G.lerp(1.5, 0.62, day);
        sky.mesh.position.copy(focus);

        // 환경맵(PMREM)은 비싸므로 태양이 약 1.5도 이상 움직였을 때만 다시 굽는다 (예전: 2초마다)
        if (envDirty || envSunDir.dot(sunDir) < 0.99966) { envDirty = false; envSunDir.copy(sunDir); refreshEnv(); }
      },
    };
    computeSun();
    return api;
  };
})();
