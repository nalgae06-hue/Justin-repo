// 상호작용: 바라보는 방향의 가까운 대상에 [E]
(function () {
  const G = window.G;

  G.Interaction = function (player, camera) {
    const items = [];
    let current = null, ePrev = false;
    const tmp = new THREE.Vector3(), look = new THREE.Vector3();

    const api = {
      items,
      // item: { pos(Vector3), label, range, use():bool(제거여부), mesh?, available?() }
      add(item) { item.range = item.range || 2.4; items.push(item); return item; },
      remove(item) {
        const i = items.indexOf(item); if (i >= 0) items.splice(i, 1);
        if (item.mesh && item.mesh.parent) item.mesh.parent.remove(item.mesh);
      },
      update() {
        current = null;
        if (!player.enabled) { G.hud.prompt(null); return; }
        camera.getWorldDirection(look);
        let best = Infinity;
        for (const it of items) {
          if (it.available && !it.available()) continue;
          const p = it.dynamicPos ? it.dynamicPos() : it.pos;
          tmp.copy(p).sub(camera.position);
          const d = tmp.length();
          if (d > it.range + 1.7) continue;
          const dot = tmp.normalize().dot(look);
          const score = d * (2 - dot);
          if (dot > (it.wide ? -1 : 0.82) && score < best) { best = score; current = it; }
        }
        G.hud.prompt(current ? current.label + '  <b>[E]</b>' : null);
        const e = !!player.keys.KeyE;
        if (e && !ePrev && current) {
          if (current.use()) api.remove(current);
        }
        ePrev = e;
      },
    };
    return api;
  };
})();
