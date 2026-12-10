// 식생: 야자수, 정글 나무, 바위, 풀 — 모두 인스턴싱
(function () {
  const G = window.G;
  const V = (G.vegetation = { colliders: [], palmTops: [] });
  G.windUniform = { value: 0 };

  function addWind(mat, strength, heightRef, axis) {
    axis = axis || 'position.y';
    mat.onBeforeCompile = (shader) => {
      shader.uniforms.uWind = G.windUniform;
      shader.vertexShader = 'uniform float uWind;\n' + shader.vertexShader.replace(
        '#include <begin_vertex>',
        `#include <begin_vertex>
         #ifdef USE_INSTANCING
           vec3 ip = vec3(instanceMatrix[3][0], instanceMatrix[3][1], instanceMatrix[3][2]);
         #else
           vec3 ip = vec3(0.0);
         #endif
         float hw = clamp(${axis} / ${heightRef.toFixed(2)}, 0.0, 1.0);
         float ph = uWind * 1.6 + ip.x * 0.21 + ip.z * 0.17;
         transformed.x += (sin(ph) + 0.4 * sin(ph * 2.7)) * ${strength.toFixed(3)} * hw;
         transformed.z += cos(ph * 0.8) * ${(strength * 0.6).toFixed(3)} * hw;`
      );
    };
  }

  function placeable(T, x, z, minH, maxH, maxSlope) {
    const h = T.heightAt(x, z);
    if (h < minH || h > maxH) return null;
    if (T.slopeAt(x, z) > maxSlope) return null;
    return h;
  }

  V.build = function (scene, tex, avoid) {
    const T = G.terrain, rnd = G.rng(2024);
    const m4 = new THREE.Matrix4(), q = new THREE.Quaternion(), e = new THREE.Euler();
    const p = new THREE.Vector3(), s = new THREE.Vector3();
    const R = T.ISLAND_R * 1.3;
    const farFromAvoid = (x, z, d) => !avoid || Math.hypot(x - avoid.x, z - avoid.z) > d;

    // ---------- 야자수 ----------
    const TRUNK_H = 9, BEND = 1.7;
    const trunkGeo = new THREE.CylinderGeometry(0.15, 0.27, TRUNK_H, 9, 14);
    trunkGeo.translate(0, TRUNK_H / 2, 0);
    { const a = trunkGeo.attributes.position;
      for (let i = 0; i < a.count; i++) { const t = a.getY(i) / TRUNK_H; a.setX(i, a.getX(i) + BEND * t * t); }
      trunkGeo.computeVertexNormals(); }
    const barkTex = tex.bark; barkTex.repeat.set(1, 6);
    const trunkMat = new THREE.MeshStandardMaterial({ map: barkTex, roughness: 0.95, color: 0xb8a58a });
    addWind(trunkMat, 0.12, TRUNK_H);

    const L = 4.4;
    const frondGeo = new THREE.PlaneGeometry(1.5, L, 1, 12);
    { const a = frondGeo.attributes.position;
      for (let i = 0; i < a.count; i++) {
        const w = a.getX(i), sl = a.getY(i) + L / 2; // 0..L
        const t = sl / L;
        const x = sl * 0.95;
        const y = sl * 0.55 - t * t * L * 0.95 - Math.abs(w) * 0.35;
        a.setXYZ(i, x, y, w);
      }
      frondGeo.computeVertexNormals(); }
    const frondTex = tex.frond;
    const frondMat = new THREE.MeshStandardMaterial({ map: frondTex, alphaTest: 0.45, side: THREE.DoubleSide, roughness: 0.75, color: 0xc8d8a0 });
    addWind(frondMat, 0.25, 4.0, 'position.x');

    const palms = [];
    for (let tries = 0; tries < 20000 && palms.length < 280; tries++) {
      const x = (rnd() * 2 - 1) * R, z = (rnd() * 2 - 1) * R;
      const h = placeable(T, x, z, 1.4, 34, 0.45);
      if (h === null || !farFromAvoid(x, z, 9)) continue;
      // 해안가에 더 많이
      if (h > 8 && rnd() > 0.35) continue;
      palms.push({ x, z, h, rot: rnd() * Math.PI * 2, sc: 0.7 + rnd() * 0.55 });
    }
    // 시작 지점 주변 확정 배치 (밋밋하지 않도록)
    if (avoid) for (let k = 0; k < 6; k++) {
      const a = k * 1.05 + 0.3, d = 14 + k * 3;
      const x = avoid.x + Math.cos(a) * d - avoid.out.x * 6, z = avoid.z + Math.sin(a) * d - avoid.out.z * 6;
      const h = T.heightAt(x, z);
      if (h > 1.2) palms.push({ x, z, h, rot: rnd() * 6.28, sc: 0.8 + rnd() * 0.4 });
    }
    const FRONDS = 9;
    const trunks = new THREE.InstancedMesh(trunkGeo, trunkMat, palms.length);
    const fronds = new THREE.InstancedMesh(frondGeo, frondMat, palms.length * FRONDS);
    trunks.castShadow = true; trunks.receiveShadow = true;
    fronds.castShadow = true; fronds.receiveShadow = true;
    fronds.customDepthMaterial = new THREE.MeshDepthMaterial({ depthPacking: THREE.RGBADepthPacking, map: frondTex, alphaTest: 0.45 });
    const tint = new THREE.Color();
    palms.forEach((pl, i) => {
      // 기울기 방향: 바다 쪽
      const lean = Math.atan2(pl.z, pl.x) + (rnd() - 0.5) * 1.2;
      const rotY = -lean;
      p.set(pl.x, pl.h - 0.3, pl.z); e.set(0, rotY, 0); q.setFromEuler(e); s.setScalar(pl.sc);
      m4.compose(p, q, s); trunks.setMatrixAt(i, m4);
      const top = new THREE.Vector3(BEND, TRUNK_H, 0).multiplyScalar(pl.sc).applyEuler(e).add(p);
      V.palmTops.push(top);
      V.colliders.push({ x: pl.x, z: pl.z, r: 0.45 * pl.sc });
      for (let f = 0; f < FRONDS; f++) {
        const yaw = (f / FRONDS) * Math.PI * 2 + rnd() * 0.4;
        e.set((rnd() - 0.5) * 0.5, yaw, (rnd() - 0.2) * 0.5, 'YXZ'); q.setFromEuler(e);
        s.setScalar(pl.sc * (0.85 + rnd() * 0.3));
        m4.compose(top, q, s); fronds.setMatrixAt(i * FRONDS + f, m4);
        tint.setHSL(0.2 + rnd() * 0.05, 0.4 + rnd() * 0.2, 0.42 + rnd() * 0.12);
        fronds.setColorAt(i * FRONDS + f, tint);
      }
      e.set(0, 0, 0, 'XYZ');
    });
    scene.add(trunks, fronds);
    V.palms = palms;

    // ---------- 정글 나무 ----------
    const jTrunkGeo = new THREE.CylinderGeometry(0.22, 0.45, 8, 8, 4);
    jTrunkGeo.translate(0, 4, 0);
    const jTrunkMat = new THREE.MeshStandardMaterial({ map: tex.bark, color: 0x8a7a68, roughness: 0.95 });
    const cardGeo = new THREE.PlaneGeometry(2.6, 2.6);
    const leafMat = new THREE.MeshStandardMaterial({ map: tex.leaf, alphaTest: 0.5, side: THREE.DoubleSide, roughness: 0.8 });
    addWind(leafMat, 0.12, 1.0);
    const jungle = [];
    for (let tries = 0; tries < 30000 && jungle.length < 240; tries++) {
      const x = (rnd() * 2 - 1) * R, z = (rnd() * 2 - 1) * R;
      const h = placeable(T, x, z, 7, 50, 0.55);
      if (h === null || !farFromAvoid(x, z, 25)) continue;
      jungle.push({ x, z, h, sc: 0.8 + rnd() * 0.6 });
    }
    const CARDS = 34;
    const jTrunks = new THREE.InstancedMesh(jTrunkGeo, jTrunkMat, jungle.length);
    const cards = new THREE.InstancedMesh(cardGeo, leafMat, jungle.length * CARDS);
    jTrunks.castShadow = cards.castShadow = true;
    jTrunks.receiveShadow = cards.receiveShadow = true;
    cards.customDepthMaterial = new THREE.MeshDepthMaterial({ depthPacking: THREE.RGBADepthPacking, map: tex.leaf, alphaTest: 0.5 });
    jungle.forEach((t, i) => {
      p.set(t.x, t.h - 0.3, t.z); q.identity(); s.set(t.sc, t.sc * (0.9 + rnd() * 0.3), t.sc);
      m4.compose(p, q, s); jTrunks.setMatrixAt(i, m4);
      V.colliders.push({ x: t.x, z: t.z, r: 0.6 * t.sc });
      const cy = t.h + 7.5 * t.sc;
      for (let c = 0; c < CARDS; c++) {
        const u = rnd() * Math.PI * 2, v = Math.acos(rnd() * 2 - 1), rr = (2.2 + rnd() * 1.4) * t.sc;
        p.set(t.x + Math.sin(v) * Math.cos(u) * rr, cy + Math.cos(v) * rr * 0.6, t.z + Math.sin(v) * Math.sin(u) * rr);
        e.set(rnd() * 6.28, rnd() * 6.28, rnd() * 6.28); q.setFromEuler(e);
        s.setScalar(t.sc * (0.8 + rnd() * 0.6));
        m4.compose(p, q, s); cards.setMatrixAt(i * CARDS + c, m4);
        tint.setHSL(0.24 + rnd() * 0.06, 0.45, 0.28 + rnd() * 0.14);
        cards.setColorAt(i * CARDS + c, tint);
      }
    });
    scene.add(jTrunks, cards);

    // ---------- 바위 ----------
    const rockGeo = new THREE.IcosahedronGeometry(1, 2);
    { const n = G.makeSimplex(555), a = rockGeo.attributes.position;
      for (let i = 0; i < a.count; i++) {
        p.fromBufferAttribute(a, i);
        const d = 1 + n(p.x * 1.3, p.y * 1.3 + p.z) * 0.25 + n(p.x * 3 + 9, p.z * 3) * 0.08;
        p.multiplyScalar(d); if (p.y < -0.3) p.y = -0.3 + (p.y + 0.3) * 0.3;
        a.setXYZ(i, p.x, p.y, p.z);
      }
      rockGeo.computeVertexNormals(); }
    const rockMat = new THREE.MeshStandardMaterial({ color: 0x8a857c, map: tex.detail.map, normalMap: tex.detail.normal, roughness: 0.9 });
    const rocks = [];
    for (let tries = 0; tries < 20000 && rocks.length < 320; tries++) {
      const x = (rnd() * 2 - 1) * R, z = (rnd() * 2 - 1) * R;
      const h = placeable(T, x, z, -3, 80, 1.2);
      if (h === null || !farFromAvoid(x, z, 6)) continue;
      rocks.push({ x, z, h, sc: 0.3 + Math.pow(rnd(), 3) * 3.2 });
    }
    const rockMesh = new THREE.InstancedMesh(rockGeo, rockMat, rocks.length);
    rockMesh.castShadow = rockMesh.receiveShadow = true;
    rocks.forEach((r, i) => {
      p.set(r.x, r.h - r.sc * 0.2, r.z); e.set(rnd() * 0.5, rnd() * 6.28, rnd() * 0.5); q.setFromEuler(e);
      s.set(r.sc * (0.8 + rnd() * 0.5), r.sc * (0.5 + rnd() * 0.4), r.sc * (0.8 + rnd() * 0.5));
      m4.compose(p, q, s); rockMesh.setMatrixAt(i, m4);
      tint.setHSL(0.08, 0.05 + rnd() * 0.08, 0.35 + rnd() * 0.2); rockMesh.setColorAt(i, tint);
      if (r.sc > 0.7) V.colliders.push({ x: r.x, z: r.z, r: r.sc * 0.85 });
    });
    scene.add(rockMesh);

    // ---------- 풀 ----------
    const gp = [];
    for (let k = 0; k < 3; k++) {
      const pl = new THREE.PlaneGeometry(1.1, 0.75); pl.translate(0, 0.375, 0); pl.rotateY((k / 3) * Math.PI);
      gp.push(pl);
    }
    const grassGeo = mergeGeos(gp);
    { const nn = grassGeo.attributes.normal; for (let i = 0; i < nn.count; i++) nn.setXYZ(i, 0, 1, 0); }
    const grassMat = new THREE.MeshStandardMaterial({ map: tex.grass, alphaTest: 0.4, side: THREE.DoubleSide, roughness: 0.9 });
    addWind(grassMat, 0.12, 0.75);
    const grass = [];
    for (let tries = 0; tries < 80000 && grass.length < 14000; tries++) {
      const x = (rnd() * 2 - 1) * R, z = (rnd() * 2 - 1) * R;
      const h = placeable(T, x, z, 3.6, 46, 0.5);
      if (h === null) continue;
      grass.push({ x, z, h });
    }
    const grassMesh = new THREE.InstancedMesh(grassGeo, grassMat, grass.length);
    grassMesh.receiveShadow = true;
    grass.forEach((g, i) => {
      p.set(g.x, g.h - 0.05, g.z); e.set(0, rnd() * 6.28, 0); q.setFromEuler(e);
      const sc = 0.7 + rnd() * 0.9; s.set(sc, sc * (0.7 + rnd() * 0.6), sc);
      m4.compose(p, q, s); grassMesh.setMatrixAt(i, m4);
      tint.setHSL(0.17 + rnd() * 0.07, 0.4 + rnd() * 0.2, 0.45 + rnd() * 0.15); grassMesh.setColorAt(i, tint);
    });
    scene.add(grassMesh);

    // 충돌 격자
    V.grid = new Map();
    for (const c of V.colliders) {
      const k = Math.floor(c.x / 10) + ',' + Math.floor(c.z / 10);
      if (!V.grid.has(k)) V.grid.set(k, []);
      V.grid.get(k).push(c);
    }
  };

  V.nearColliders = function (x, z) {
    const out = [], cx = Math.floor(x / 10), cz = Math.floor(z / 10);
    for (let i = -1; i <= 1; i++) for (let j = -1; j <= 1; j++) {
      const a = V.grid.get(cx + i + ',' + (cz + j)); if (a) out.push(...a);
    }
    return out;
  };

  function mergeGeos(list) {
    const pos = [], nrm = [], uv = [], idx = [];
    let off = 0;
    for (const g of list) {
      const a = g.attributes;
      pos.push(...a.position.array); nrm.push(...a.normal.array); uv.push(...a.uv.array);
      for (const i of g.index.array) idx.push(i + off);
      off += a.position.count;
    }
    const m = new THREE.BufferGeometry();
    m.setAttribute('position', new THREE.Float32BufferAttribute(pos, 3));
    m.setAttribute('normal', new THREE.Float32BufferAttribute(nrm, 3));
    m.setAttribute('uv', new THREE.Float32BufferAttribute(uv, 2));
    m.setIndex(idx);
    return m;
  }
  G.mergeGeos = mergeGeos;
})();
