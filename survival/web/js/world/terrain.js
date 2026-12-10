// 섬 지형: 절차적 높이맵, 해변/초지/정글/암반 블렌딩
(function () {
  const G = window.G;
  const T = (G.terrain = {});
  T.SIZE = 1100;
  T.SEG = 320;
  T.ISLAND_R = 360;
  T.MOUNTAIN = { x: 70, z: -60 };

  const nA = G.makeSimplex(1337), nB = G.makeSimplex(7331), nC = G.makeSimplex(4242);
  const sm = G.smoothstep;

  T.rawHeight = function (x, z) {
    const r = Math.hypot(x, z) / T.ISLAND_R;
    const warp = G.fbm(nA, x * 0.0025 + 10, z * 0.0025 - 5, 4) * 0.38;
    const c = 1 - (r + warp); // 양수 = 내륙
    let h;
    if (c < -0.35) h = -26;
    else if (c < 0) h = -26 + 24.5 * sm(-0.35, 0, c);
    else if (c < 0.07) h = -1.5 + 4.0 * (c / 0.07);
    else {
      const inland = sm(0.07, 0.35, c);
      const hills = (G.fbm(nB, x * 0.006, z * 0.006, 5) * 0.5 + 0.5) * 22 * inland;
      const dx = x - T.MOUNTAIN.x, dz = z - T.MOUNTAIN.z;
      const md = Math.exp(-(dx * dx + dz * dz) / (2 * 95 * 95));
      const mount = md * (50 + 40 * G.ridged(nA, x * 0.008, z * 0.008, 5)) * sm(0.1, 0.45, c);
      h = 2.5 + hills + mount;
    }
    h += G.fbm(nB, x * 0.05, z * 0.05, 3) * (h > 3 ? 1.2 : 0.25);
    return h;
  };

  T.build = function (scene, detailTex) {
    const N = T.SEG + 1, half = T.SIZE / 2, step = T.SIZE / T.SEG;
    T.N = N; T.half = half; T.step = step;
    const heights = (T.heights = new Float32Array(N * N));
    const geo = new THREE.PlaneGeometry(T.SIZE, T.SIZE, T.SEG, T.SEG);
    geo.rotateX(-Math.PI / 2);
    const pos = geo.attributes.position;
    for (let i = 0; i < pos.count; i++) {
      const x = pos.getX(i), z = pos.getZ(i);
      const ix = Math.round((x + half) / step), iz = Math.round((z + half) / step);
      const h = T.rawHeight(x, z);
      heights[iz * N + ix] = h;
      pos.setY(i, h);
    }
    geo.computeVertexNormals();

    // 정점 색
    const nrm = geo.attributes.normal;
    const colors = new Float32Array(pos.count * 3);
    const C = (hex) => new THREE.Color(hex);
    const pal = {
      seabed: C(0x9a8a68), wet: C(0x8f7c5a), sand: C(0xd4b47c), dry: C(0xc7a26a),
      grass: C(0x5f7a2a), jungle: C(0x34491d), dirt: C(0x6b5a3e), rock: C(0x6f6b64), rockDark: C(0x4b4844),
    };
    const col = new THREE.Color(), tmp = new THREE.Color();
    for (let i = 0; i < pos.count; i++) {
      const x = pos.getX(i), y = pos.getY(i), z = pos.getZ(i);
      const slope = 1 - nrm.getY(i);
      const n1 = nC(x * 0.02, z * 0.02) * 0.5 + 0.5;
      const n2 = nC(x * 0.11 + 50, z * 0.11) * 0.5 + 0.5;
      if (y < -0.4) col.copy(pal.seabed).lerp(pal.wet, sm(-6, -0.4, y));
      else if (y < 0.7) col.copy(pal.wet).lerp(pal.sand, sm(-0.4, 0.7, y));
      else if (y < 3.2) col.copy(pal.sand).lerp(pal.dry, n2 * 0.6);
      else {
        col.copy(pal.grass).lerp(pal.jungle, sm(0.3, 0.7, n1));
        col.lerp(pal.dirt, sm(0.55, 0.85, n2) * 0.5);
        tmp.copy(pal.dry); col.lerp(tmp, 1 - sm(3.2, 5.0, y));
      }
      // 암반: 경사 또는 고도
      const rockF = Math.max(sm(0.28, 0.45, slope), sm(48, 62, y + n1 * 8));
      if (y > 0.5 && rockF > 0) { tmp.copy(pal.rock).lerp(pal.rockDark, n2); col.lerp(tmp, rockF); }
      const v = 0.9 + n2 * 0.2;
      colors[i * 3] = col.r * v; colors[i * 3 + 1] = col.g * v; colors[i * 3 + 2] = col.b * v;
    }
    geo.setAttribute('color', new THREE.BufferAttribute(colors, 3));

    detailTex.map.repeat.set(180, 180);
    detailTex.normal.repeat.set(180, 180);
    const mat = new THREE.MeshStandardMaterial({
      vertexColors: true, map: detailTex.map, normalMap: detailTex.normal,
      normalScale: new THREE.Vector2(0.9, 0.9), roughness: 0.93, metalness: 0,
    });
    const mesh = new THREE.Mesh(geo, mat);
    mesh.receiveShadow = true;
    mesh.castShadow = true;
    scene.add(mesh);
    T.mesh = mesh;

    // 물 셰이더용 수심 텍스처
    const S = 256, data = new Uint8Array(S * S * 4);
    for (let j = 0; j < S; j++) for (let i = 0; i < S; i++) {
      const x = -half + ((i + 0.5) / S) * T.SIZE, z = -half + ((j + 0.5) / S) * T.SIZE;
      const h = T.heightAt(x, z);
      const v = G.clamp((h + 30) / 40, 0, 1) * 255;
      const k = (j * S + i) * 4;
      data[k] = v; data[k + 1] = v; data[k + 2] = v; data[k + 3] = 255;
    }
    const tex = new THREE.DataTexture(data, S, S, THREE.RGBAFormat);
    tex.magFilter = THREE.LinearFilter; tex.minFilter = THREE.LinearFilter;
    tex.needsUpdate = true;
    T.heightTex = tex;
    return mesh;
  };

  T.heightAt = function (x, z) {
    const fx = (x + T.half) / T.step, fz = (z + T.half) / T.step;
    if (fx < 0 || fz < 0 || fx >= T.N - 1 || fz >= T.N - 1) return -26;
    const ix = Math.floor(fx), iz = Math.floor(fz), tx = fx - ix, tz = fz - iz;
    const N = T.N, h = T.heights;
    const a = h[iz * N + ix], b = h[iz * N + ix + 1], c = h[(iz + 1) * N + ix], d = h[(iz + 1) * N + ix + 1];
    return (a + (b - a) * tx) * (1 - tz) + (c + (d - c) * tx) * tz;
  };

  T.slopeAt = function (x, z) {
    const e = 1.5;
    const dx = (T.heightAt(x + e, z) - T.heightAt(x - e, z)) / (2 * e);
    const dz = (T.heightAt(x, z + e) - T.heightAt(x, z - e)) / (2 * e);
    return Math.hypot(dx, dz); // tan(경사각)
  };

  T.surfaceAt = function (x, z) {
    const h = T.heightAt(x, z);
    if (h < 0.1) return 'water';
    if (h < 3.3) return 'sand';
    if (T.slopeAt(x, z) > 0.6 || h > 55) return 'rock';
    return 'grass';
  };

  // 해안선 탐색: 주어진 각도에서 바다 → 육지로 들어오며 높이가 target 을 넘는 지점
  T.findShore = function (angle, target) {
    const dx = Math.cos(angle), dz = Math.sin(angle);
    for (let r = 520; r > 0; r -= 0.5) {
      if (T.heightAt(dx * r, dz * r) > target) return new THREE.Vector3(dx * r, 0, dz * r);
    }
    return new THREE.Vector3();
  };
})();
