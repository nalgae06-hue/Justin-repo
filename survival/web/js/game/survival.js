// 생존 수치: 체력·허기·갈증·기력 + 상태에 따른 독백
(function () {
  const G = window.G;

  G.Survival = function () {
    const s = { health: 100, hunger: 82, thirst: 70, stamina: 100, dead: false, cause: '' };
    const said = {};
    function once(key, cond, text) {
      if (cond && !said[key]) { said[key] = true; G.hud.thought(text, 5); }
      if (!cond && said[key] && key.endsWith('_r')) said[key] = false;
    }

    s.update = function (dt, player, env) {
      if (s.dead) return;
      const day = env.dayFactor();
      const heat = 1 + 0.4 * G.smoothstep(0.5, 0.9, env.sunDir.y); // 한낮 더위
      s.hunger -= dt * 0.045;
      s.thirst -= dt * 0.07 * heat * (player.sprinting ? 1.8 : 1);

      if (player.sprinting) s.stamina -= dt * 15;
      else if (player.swimming && player.moving) s.stamina -= dt * 2.6;
      else s.stamina += dt * (player.moving ? 6 : 11) * (s.hunger > 15 ? 1 : 0.5);

      if (s.hunger <= 0) s.health -= dt * 0.25;
      if (s.thirst <= 0) s.health -= dt * 0.45;
      if (player.swimming && s.stamina <= 0) { s.health -= dt * 7; once('drown_r', true, '팔에 힘이 들어가지 않는다... 숨이...'); }
      else said['drown_r'] = false;
      if (s.hunger > 50 && s.thirst > 50 && s.health < 100) s.health += dt * 0.08;

      s.hunger = G.clamp(s.hunger, 0, 100);
      s.thirst = G.clamp(s.thirst, 0, 100);
      s.stamina = G.clamp(s.stamina, 0, 100);
      s.health = G.clamp(s.health, 0, 100);

      once('th50', s.thirst < 50, '입술이 갈라지기 시작했다.');
      once('th25', s.thirst < 25, '물... 물이 필요해. 머리가 울린다.');
      once('hu40', s.hunger < 40, '속이 쓰리다. 마지막으로 먹은 게 기내식이었나.');
      once('hu15', s.hunger < 15, '손이 떨린다. 뭐라도 먹어야 한다.');
      once('hp30', s.health < 30, '이대로는... 오래 못 버틴다.');
      once('night', day < 0.1 && env.time.running, '해가 졌다. 어둠 속에서 무언가 움직이는 소리가 들린다.');

      if (s.health <= 0) {
        s.dead = true;
        s.cause = s.thirst <= 0 ? '탈수' : s.hunger <= 0 ? '굶주림' : player.swimming ? '익사' : '부상';
      }
    };

    s.damage = function (amount, reason) {
      s.health = G.clamp(s.health - amount, 0, 100);
      G.hud.flashDamage();
      if (s.health <= 0 && !s.dead) { s.dead = true; s.cause = reason || '부상'; }
    };
    return s;
  };
})();
