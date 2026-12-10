// 추락 잔해, 연기, 코코넛 등 소품
(function () {
  const G = window.G;
  const P = (G.props = { smoke: [] });

  P.buildWreck = function (scene, B, out, side, tex) {
    const T = G.terrain;
    const group = new THREE.Group();
    const metal = new THREE.MeshStandardMaterial({ color: 0xb9bcbf, metalness: 0.75, roughness: 0.42, map: tex.detail.map });
    const paint = new THREE.MeshStandardMaterial({ color: 0x1d3b5c, metalness: 0.5, roughness: 0.5 });
    const burnt = new THREE.MeshStandardMaterial({ color: 0x1a1816, metalness: 0.3, roughness: 0.9 });
    const at = (o, s, up) => {
      const v = B.clone().addScaledVector(out, o).addScaledVector(side, s);
      v.y = T.heightAt(v.x, v.z) + (up || 0);
      return v;
    };
    const yawOut = Math.atan2(out.x, out.z);

    // 동체 파편 (찢어진 원통)
    const fus = new THREE.Mesh(new THREE.CylinderGeometry(2.1, 2.1, 7, 28, 1, true, 0, Math.PI * 1.25), metal);
    fus.material.side = THREE.DoubleSide;
    fus.position.copy(at(-2, 9, 0.6));
    fus.rotation.set(Math.PI / 2 + 0.15, 0, yawOut + 0.9);
    fus.castShadow = fus.receiveShadow = true;
    group.add(fus);
    const stripe = new THREE.Mesh(new THREE.CylinderGeometry(2.13, 2.13, 7, 28, 1, true, 0.3, 0.5), paint);
    stripe.material.side = THREE.DoubleSide;
    stripe.position.copy(fus.position); stripe.rotation.copy(fus.rotation);
    group.add(stripe);
    const scorch = new THREE.Mesh(new THREE.CylinderGeometry(2.12, 2.12, 2.2, 28, 1, true, 2.4, 1.4), burnt);
    scorch.material.side = THREE.DoubleSide;
    scorch.position.copy(fus.position); scorch.rotation.copy(fus.rotation);
    group.add(scorch);

    // 날개 조각
    const wingGeo = new THREE.BoxGeometry(6, 0.18, 2.2);
    const wing = new THREE.Mesh(wingGeo, metal);
    wing.position.copy(at(3, -6, 0.3));
    wing.rotation.set(0.12, yawOut + 0.4, -0.25);
    wing.castShadow = wing.receiveShadow = true;
    group.add(wing);

    // 좌석, 가방, 파편
    const seatMat = new THREE.MeshStandardMaterial({ color: 0x2a2f38, roughness: 0.85 });
    const seat = new THREE.Group();
    const base = new THREE.Mesh(new THREE.BoxGeometry(0.55, 0.18, 0.55), seatMat);
    const back = new THREE.Mesh(new THREE.BoxGeometry(0.55, 0.75, 0.15), seatMat);
    back.position.set(0, 0.4, -0.22); back.rotation.x = -0.2;
    seat.add(base, back);
    seat.traverse((o) => (o.castShadow = true));
    seat.position.copy(at(1.5, 4, 0.15)); seat.rotation.set(0.3, 1.2, 1.4);
    group.add(seat);

    const caseMat = new THREE.MeshStandardMaterial({ color: 0x5a3b26, roughness: 0.7 });
    const suitcase = new THREE.Mesh(new THREE.BoxGeometry(0.75, 0.28, 0.5), caseMat);
    suitcase.position.copy(at(0.5, 2.2, 0.12)); suitcase.rotation.set(0, 0.6, 0.1);
    suitcase.castShadow = true;
    group.add(suitcase);

    const r = G.rng(88);
    for (let i = 0; i < 26; i++) {
      const g = new THREE.BoxGeometry(0.2 + r() * 1.2, 0.04 + r() * 0.06, 0.2 + r() * 0.8);
      const m = new THREE.Mesh(g, r() > 0.6 ? burnt : metal);
      m.position.copy(at((r() - 0.3) * 22, (r() - 0.5) * 30, 0.03));
      m.rotation.set(r() * 0.4, r() * 6.28, r() * 0.4);
      m.castShadow = true;
      group.add(m);
    }
    scene.add(group);

    // 연기
    const smokeTex = tex.dot;
    const origin = fus.position.clone().add(new THREE.Vector3(0, 1.2, 0));
    for (let i = 0; i < 40; i++) {
      const mat = new THREE.SpriteMaterial({ map: smokeTex, color: 0x3a3836, transparent: true, depthWrite: false, opacity: 0 });
      const sp = new THREE.Sprite(mat);
      sp.userData = { age: (i / 40) * 14, life: 14, origin };
      scene.add(sp);
      P.smoke.push(sp);
    }
    P.wreck = { group, suitcase, fuselage: fus };
    return P.wreck;
  };

  P.update = function (dt, t) {
    for (const sp of P.smoke) {
      const u = sp.userData;
      u.age += dt;
      if (u.age > u.life) u.age -= u.life;
      const k = u.age / u.life;
      const drift = k * k * 14;
      sp.position.set(u.origin.x + drift + Math.sin(t * 0.3 + u.life * k * 3) * 0.6, u.origin.y + k * 22, u.origin.z + drift * 0.4);
      sp.scale.setScalar(1.2 + k * 9);
      sp.material.opacity = Math.sin(k * Math.PI) * 0.35;
    }
  };

  P.buildCoconuts = function (scene, palmTops, rnd) {
    const T = G.terrain;
    const geo = new THREE.SphereGeometry(0.14, 12, 10);
    geo.scale(1, 1.15, 1);
    const mat = new THREE.MeshStandardMaterial({ color: 0x5b3f22, roughness: 0.8 });
    const list = [];
    palmTops.forEach((top, i) => {
      if (rnd() > 0.35) return;
      const n = 1 + Math.floor(rnd() * 2);
      for (let k = 0; k < n; k++) {
        const a = rnd() * 6.28, d = 0.8 + rnd() * 2.2;
        const x = top.x + Math.cos(a) * d, z = top.z + Math.sin(a) * d;
        const h = T.heightAt(x, z);
        if (h < 0.3) continue;
        const m = new THREE.Mesh(geo, mat);
        m.position.set(x, h + 0.11, z);
        m.rotation.set(rnd() * 3, rnd() * 3, rnd() * 3);
        m.castShadow = true;
        scene.add(m);
        list.push(m);
      }
    });
    return list;
  };
})();
