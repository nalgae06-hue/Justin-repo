// 절차적 텍스처 생성 (외부 이미지 없이 파일 하나로 실행되도록)
(function () {
  const G = window.G;
  const TX = (G.tex = {});

  // 타일링되는 값 노이즈 (0..1)
  TX.tileNoise = function (size, seed, octaves, basePeriod) {
    const r = G.rng(seed);
    const out = new Float32Array(size * size);
    let amp = 0.5, total = 0;
    for (let o = 0; o < octaves; o++) {
      const period = basePeriod * Math.pow(2, o);
      const grid = new Float32Array(period * period);
      for (let i = 0; i < grid.length; i++) grid[i] = r();
      for (let y = 0; y < size; y++) {
        const gy = (y / size) * period, y0 = Math.floor(gy), fy = gy - y0;
        const sy = fy * fy * (3 - 2 * fy);
        for (let x = 0; x < size; x++) {
          const gx = (x / size) * period, x0 = Math.floor(gx), fx = gx - x0;
          const sx = fx * fx * (3 - 2 * fx);
          const x1 = (x0 + 1) % period, y1 = (y0 + 1) % period;
          const a = grid[y0 * period + x0], b = grid[y0 * period + x1];
          const c = grid[y1 * period + x0], d = grid[y1 * period + x1];
          out[y * size + x] += amp * ((a + (b - a) * sx) * (1 - sy) + (c + (d - c) * sx) * sy);
        }
      }
      total += amp; amp *= 0.5;
    }
    for (let i = 0; i < out.length; i++) out[i] /= total;
    return out;
  };

  function canvas(w, h) {
    const c = document.createElement('canvas');
    c.width = w; c.height = h;
    return c;
  }

  TX.detail = function () {
    const S = 256;
    const n = TX.tileNoise(S, 11, 6, 4);
    const r = G.rng(99);
    const c = canvas(S, S), ctx = c.getContext('2d');
    const img = ctx.createImageData(S, S);
    for (let i = 0; i < S * S; i++) {
      let v = 0.72 + 0.28 * n[i] + (r() - 0.5) * 0.08;
      v = Math.min(1, Math.max(0, v)) * 255;
      img.data[i * 4] = v; img.data[i * 4 + 1] = v; img.data[i * 4 + 2] = v; img.data[i * 4 + 3] = 255;
    }
    ctx.putImageData(img, 0, 0);
    const t = new THREE.CanvasTexture(c);
    t.wrapS = t.wrapT = THREE.RepeatWrapping;
    t.colorSpace = THREE.SRGBColorSpace;
    t.anisotropy = 8;

    // 노멀맵
    const n2 = TX.tileNoise(S, 23, 6, 8);
    const c2 = canvas(S, S), ctx2 = c2.getContext('2d');
    const img2 = ctx2.createImageData(S, S);
    const H = (x, y) => n2[((y + S) % S) * S + ((x + S) % S)] + 0.15 * r();
    for (let y = 0; y < S; y++) for (let x = 0; x < S; x++) {
      const dx = (H(x + 1, y) - H(x - 1, y)) * 3.0;
      const dy = (H(x, y + 1) - H(x, y - 1)) * 3.0;
      const l = Math.hypot(dx, dy, 1);
      const i = (y * S + x) * 4;
      img2.data[i] = ((-dx / l) * 0.5 + 0.5) * 255;
      img2.data[i + 1] = ((-dy / l) * 0.5 + 0.5) * 255;
      img2.data[i + 2] = ((1 / l) * 0.5 + 0.5) * 255;
      img2.data[i + 3] = 255;
    }
    ctx2.putImageData(img2, 0, 0);
    const tn = new THREE.CanvasTexture(c2);
    tn.wrapS = tn.wrapT = THREE.RepeatWrapping;
    tn.anisotropy = 8;
    return { map: t, normal: tn };
  };

  TX.palmFrond = function () {
    const W = 128, H = 512;
    const c = canvas(W, H), ctx = c.getContext('2d');
    const r = G.rng(5);
    ctx.clearRect(0, 0, W, H);
    // 잎자루(아래=줄기 쪽). 캔버스 y=0이 텍스처 위쪽(v=1)=잎 끝
    for (let i = 0; i < 70; i++) {
      const t = i / 70;
      const y = H - 20 - t * (H - 30);
      const len = (W * 0.5) * Math.sin(Math.min(1, t * 1.2 + 0.1) * Math.PI * 0.95) * (0.85 + r() * 0.2);
      const g = 70 + r() * 40, rr = 45 + r() * 30;
      ctx.strokeStyle = `rgb(${rr},${g + 20},${25 + r() * 20})`;
      ctx.lineWidth = 3.2 - t * 1.5;
      for (const side of [-1, 1]) {
        ctx.beginPath();
        ctx.moveTo(W / 2, y);
        ctx.quadraticCurveTo(W / 2 + side * len * 0.5, y - 10, W / 2 + side * len, y - 26 - r() * 8);
        ctx.stroke();
      }
    }
    ctx.strokeStyle = '#6b6232';
    ctx.lineWidth = 4;
    ctx.beginPath(); ctx.moveTo(W / 2, H); ctx.lineTo(W / 2, 10); ctx.stroke();
    const t = new THREE.CanvasTexture(c);
    t.colorSpace = THREE.SRGBColorSpace;
    t.anisotropy = 4;
    return t;
  };

  TX.leafCluster = function () {
    const S = 256;
    const c = canvas(S, S), ctx = c.getContext('2d');
    const r = G.rng(77);
    for (let i = 0; i < 160; i++) {
      const a = r() * Math.PI * 2, d = Math.sqrt(r()) * S * 0.4;
      const x = S / 2 + Math.cos(a) * d, y = S / 2 + Math.sin(a) * d;
      const g = 55 + r() * 50;
      ctx.fillStyle = `rgb(${25 + r() * 25},${g},${18 + r() * 15})`;
      ctx.save(); ctx.translate(x, y); ctx.rotate(r() * Math.PI * 2);
      ctx.beginPath(); ctx.ellipse(0, 0, 14 + r() * 8, 6 + r() * 3, 0, 0, Math.PI * 2); ctx.fill();
      ctx.restore();
    }
    const t = new THREE.CanvasTexture(c);
    t.colorSpace = THREE.SRGBColorSpace;
    return t;
  };

  TX.grass = function () {
    const W = 128, H = 128;
    const c = canvas(W, H), ctx = c.getContext('2d');
    const r = G.rng(31);
    for (let i = 0; i < 45; i++) {
      const x = 8 + r() * (W - 16);
      const h = H * (0.45 + r() * 0.55);
      const lean = (r() - 0.5) * 30;
      const g = 90 + r() * 60;
      ctx.strokeStyle = `rgb(${60 + r() * 50},${g},${30 + r() * 20})`;
      ctx.lineWidth = 1.5 + r() * 2;
      ctx.beginPath(); ctx.moveTo(x, H);
      ctx.quadraticCurveTo(x + lean * 0.3, H - h * 0.5, x + lean, H - h); ctx.stroke();
    }
    const t = new THREE.CanvasTexture(c);
    t.colorSpace = THREE.SRGBColorSpace;
    return t;
  };

  TX.bark = function () {
    const W = 64, H = 256;
    const c = canvas(W, H), ctx = c.getContext('2d');
    const r = G.rng(3);
    ctx.fillStyle = '#6e5b45'; ctx.fillRect(0, 0, W, H);
    for (let y = 0; y < H; y += 6 + r() * 5) {
      ctx.fillStyle = `rgba(30,22,15,${0.35 + r() * 0.3})`;
      ctx.fillRect(0, y, W, 1.5 + r() * 2);
    }
    for (let i = 0; i < 300; i++) {
      ctx.fillStyle = `rgba(${r() > 0.5 ? 200 : 20},${r() > 0.5 ? 180 : 15},140,0.07)`;
      ctx.fillRect(r() * W, r() * H, 2 + r() * 4, 1 + r() * 2);
    }
    const t = new THREE.CanvasTexture(c);
    t.wrapS = t.wrapT = THREE.RepeatWrapping;
    t.colorSpace = THREE.SRGBColorSpace;
    return t;
  };

  TX.softDot = function () {
    const S = 64;
    const c = canvas(S, S), ctx = c.getContext('2d');
    const g = ctx.createRadialGradient(S / 2, S / 2, 0, S / 2, S / 2, S / 2);
    g.addColorStop(0, 'rgba(255,255,255,0.9)');
    g.addColorStop(0.4, 'rgba(255,255,255,0.35)');
    g.addColorStop(1, 'rgba(255,255,255,0)');
    ctx.fillStyle = g; ctx.fillRect(0, 0, S, S);
    return new THREE.CanvasTexture(c);
  };
})();
