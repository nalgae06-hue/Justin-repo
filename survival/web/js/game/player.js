// 1인칭 플레이어 컨트롤러: 이동, 달리기, 점프, 수영, 충돌, 발소리, 헤드밥
(function () {
  const G = window.G;

  G.Player = function (camera, dom) {
    const T = G.terrain;
    const self = {
      pos: new THREE.Vector3(), vel: new THREE.Vector3(), vy: 0,
      yaw: 0, pitch: 0, eye: 1.7, onGround: true, swimming: false, wading: false,
      sprinting: false, moving: false, enabled: false, keys: {},
      bobT: 0, stepAcc: 0, sensitivity: 0.0021, fallStartY: 0,
      events: { onLand: null, onBoundary: null },
    };

    window.addEventListener('keydown', (e) => { self.keys[e.code] = true; });
    window.addEventListener('keyup', (e) => { self.keys[e.code] = false; });
    window.addEventListener('blur', () => { self.keys = {}; });
    document.addEventListener('mousemove', (e) => {
      if (!self.enabled || document.pointerLockElement !== dom) return;
      self.yaw -= e.movementX * self.sensitivity;
      self.pitch -= e.movementY * self.sensitivity;
      self.pitch = G.clamp(self.pitch, -1.45, 1.45);
    });

    self.place = function (x, z, faceDir) {
      self.pos.set(x, T.heightAt(x, z) + self.eye, z);
      self.vel.set(0, 0, 0); self.vy = 0;
      if (faceDir) self.yaw = Math.atan2(-faceDir.x, -faceDir.z);
      self.pitch = 0;
    };

    self.forward = function (out) {
      return out.set(-Math.sin(self.yaw), 0, -Math.cos(self.yaw));
    };

    const fwd = new THREE.Vector3(), right = new THREE.Vector3(), wish = new THREE.Vector3();

    self.update = function (dt, stats, t) {
      const k = self.keys;
      const f = self.enabled ? (k.KeyW ? 1 : 0) - (k.KeyS ? 1 : 0) : 0;
      const s = self.enabled ? (k.KeyD ? 1 : 0) - (k.KeyA ? 1 : 0) : 0;
      self.forward(fwd);
      right.set(-fwd.z, 0, fwd.x);
      wish.set(0, 0, 0).addScaledVector(fwd, f).addScaledVector(right, s);
      if (wish.lengthSq() > 0) wish.normalize();

      const ground = T.heightAt(self.pos.x, self.pos.z);
      const depth = -ground;
      self.swimming = depth > 1.35;
      self.wading = !self.swimming && depth > 0.25;
      self.sprinting = !!(k.ShiftLeft || k.ShiftRight) && f > 0 && !self.swimming && stats.stamina > 2 && self.onGround;

      let speed = self.swimming ? 1.7 : self.sprinting ? 6.0 : 3.2;
      if (self.wading) speed *= 0.7;
      if (stats.hunger <= 0 || stats.thirst <= 0) speed *= 0.75;
      if (stats.health < 25) speed *= 0.8;

      const accel = self.onGround || self.swimming ? 10 : 2;
      self.vel.x += (wish.x * speed - self.vel.x) * Math.min(1, dt * accel);
      self.vel.z += (wish.z * speed - self.vel.z) * Math.min(1, dt * accel);

      // 수평 이동 + 경사 제한
      const tryMove = (dx, dz) => {
        const nx = self.pos.x + dx, nz = self.pos.z + dz;
        const nh = T.heightAt(nx, nz);
        const d = Math.hypot(dx, dz);
        if (!self.swimming && d > 1e-5 && nh > 0 && (nh - ground) / d > 1.25) return false;
        self.pos.x = nx; self.pos.z = nz; return true;
      };
      const mx = self.vel.x * dt, mz = self.vel.z * dt;
      if (!tryMove(mx, mz)) { if (!tryMove(mx, 0)) tryMove(0, mz); }

      // 나무/바위 충돌
      for (const c of G.vegetation.nearColliders(self.pos.x, self.pos.z)) {
        const dx = self.pos.x - c.x, dz = self.pos.z - c.z, d = Math.hypot(dx, dz), r = c.r + 0.35;
        if (d < r && d > 1e-4) { self.pos.x = c.x + (dx / d) * r; self.pos.z = c.z + (dz / d) * r; }
      }
      // 섬 경계
      const rr = Math.hypot(self.pos.x, self.pos.z);
      if (rr > 520) {
        self.pos.x *= 520 / rr; self.pos.z *= 520 / rr;
        if (self.events.onBoundary) self.events.onBoundary();
      }

      // 수직
      const h = T.heightAt(self.pos.x, self.pos.z);
      if (self.swimming) {
        const target = 0.28 + G.waveHeightAt(self.pos.x, self.pos.z, t) * 0.8;
        self.pos.y += (target - self.pos.y) * Math.min(1, dt * 3);
        self.vy = 0; self.onGround = false;
      } else {
        if (self.enabled && k.Space && self.onGround && stats.stamina > 8) {
          self.vy = 6.2; self.onGround = false; stats.stamina -= 7;
        }
        self.vy -= 20 * dt;
        self.pos.y += self.vy * dt;
        const floor = h + self.eye;
        if (self.pos.y <= floor) {
          if (!self.onGround && self.vy < -11 && self.events.onLand) self.events.onLand(-self.vy);
          self.pos.y = floor; self.vy = 0; self.onGround = true;
        } else if (self.pos.y - floor > 0.35) {
          self.onGround = false;
        } else if (self.vy <= 0) {
          // 내리막 붙이기
          self.pos.y = floor; self.vy = 0; self.onGround = true;
        }
      }

      // 헤드밥 + 발소리
      const hs = Math.hypot(self.vel.x, self.vel.z);
      self.moving = hs > 0.4;
      let bobY = 0, bobX = 0;
      if (self.moving && (self.onGround || self.swimming)) {
        const freq = self.swimming ? 0.9 : self.sprinting ? 2.4 : 1.9;
        self.bobT += dt * freq * Math.PI * 2 * (hs / speed || 0);
        const amp = self.swimming ? 0.05 : self.sprinting ? 0.06 : 0.035;
        bobY = Math.sin(self.bobT * 2) * amp;
        bobX = Math.cos(self.bobT) * amp * 0.6;
        self.stepAcc += hs * dt;
        const stride = self.swimming ? 1.8 : self.sprinting ? 1.6 : 1.05;
        if (self.stepAcc > stride) {
          self.stepAcc = 0;
          const surf = self.swimming || self.wading ? 'water' : T.surfaceAt(self.pos.x, self.pos.z);
          G.audio.footstep(surf, self.sprinting);
        }
      }
      camera.position.set(self.pos.x + right.x * bobX, self.pos.y + bobY, self.pos.z + right.z * bobX);
      camera.rotation.set(self.pitch, self.yaw, 0, 'YXZ');
    };

    return self;
  };
})();
