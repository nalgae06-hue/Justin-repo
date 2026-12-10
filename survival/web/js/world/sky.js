// 하늘: 태양 고도에 따른 대기 색, 태양/달, 별
(function () {
  const G = window.G;

  // 하늘·물 셰이더가 공유하는 하늘색 함수 (선형 HDR)
  G.SKY_GLSL = /* glsl */ `
    uniform vec3 uSunDir;
    vec3 skyColor(vec3 dir) {
      float sunH = uSunDir.y;
      float day = smoothstep(-0.18, 0.25, sunH);
      float sunset = smoothstep(-0.22, 0.02, sunH) * (1.0 - smoothstep(0.02, 0.38, sunH));
      float y = max(dir.y, 0.0);
      vec3 zen = mix(vec3(0.0015, 0.003, 0.009), vec3(0.06, 0.19, 0.58), day);
      vec3 hor = mix(vec3(0.010, 0.016, 0.03), vec3(0.46, 0.62, 0.82), day);
      vec3 col = mix(hor, zen, pow(y, 0.42));
      float sd = max(dot(dir, uSunDir), 0.0);
      float band = exp(-y * 5.0);
      col = mix(col, vec3(1.0, 0.38, 0.12) * (0.4 + day), sunset * band * (0.3 + 0.7 * pow(sd, 2.5)));
      col += vec3(1.0, 0.78, 0.5) * pow(sd, 10.0) * 0.4 * smoothstep(-0.12, 0.08, sunH);
      if (dir.y < 0.0) col = mix(hor, hor * 0.5, min(-dir.y * 3.0, 1.0));
      return col;
    }
  `;

  G.Sky = function () {
    const uniforms = {
      uSunDir: { value: new THREE.Vector3(0, 1, 0) },
      uMoonDir: { value: new THREE.Vector3(0, -1, 0) },
      uTime: { value: 0 },
    };
    const mat = new THREE.ShaderMaterial({
      uniforms,
      side: THREE.BackSide,
      depthWrite: false,
      fog: false,
      vertexShader: /* glsl */ `
        varying vec3 vDir;
        void main() {
          vDir = position;
          gl_Position = projectionMatrix * modelViewMatrix * vec4(position, 1.0);
        }`,
      fragmentShader: /* glsl */ `
        varying vec3 vDir;
        uniform vec3 uMoonDir;
        uniform float uTime;
        ${G.SKY_GLSL}
        float hash(vec3 p) { p = fract(p * 0.3183099 + 0.1); p *= 17.0; return fract(p.x * p.y * p.z * (p.x + p.y + p.z)); }
        void main() {
          vec3 dir = normalize(vDir);
          vec3 col = skyColor(dir);
          float sd = dot(dir, uSunDir);
          float sunVis = smoothstep(-0.04, 0.02, uSunDir.y) * smoothstep(-0.02, 0.01, dir.y);
          col += vec3(1.0, 0.85, 0.65) * smoothstep(0.99955, 0.9998, sd) * 40.0 * sunVis;
          float night = 1.0 - smoothstep(-0.25, 0.05, uSunDir.y);
          if (night > 0.0 && dir.y > 0.0) {
            vec3 cell = floor(dir * 420.0);
            float h = hash(cell);
            float star = step(0.9975, h) * (0.4 + 0.6 * sin(uTime * (1.0 + h * 3.0) + h * 80.0) * 0.5 + 0.5);
            col += vec3(0.8, 0.85, 1.0) * star * night * smoothstep(0.0, 0.2, dir.y) * 1.2;
            // 은하수 띠
            float mw = exp(-pow(dot(dir, normalize(vec3(0.3, 0.4, 1.0))) * 3.0, 2.0));
            col += vec3(0.02, 0.022, 0.03) * mw * night * hash(floor(dir * 900.0)) ;
            float md = dot(dir, uMoonDir);
            col += vec3(0.75, 0.78, 0.85) * smoothstep(0.99935, 0.9996, md) * 3.0 * night;
            col += vec3(0.04, 0.05, 0.08) * pow(max(md, 0.0), 60.0) * night;
          }
          gl_FragColor = vec4(col, 1.0);
          #include <tonemapping_fragment>
          #include <colorspace_fragment>
        }`,
    });
    const geo = new THREE.SphereGeometry(4500, 48, 24);
    const mesh = new THREE.Mesh(geo, mat);
    mesh.frustumCulled = false;
    mesh.renderOrder = -10;
    // 환경맵 생성용 사본
    const envMesh = new THREE.Mesh(geo, mat);
    return { mesh, envMesh, uniforms, material: mat };
  };

  // JS 측 하늘 지평선 색 (안개 색과 맞추기 위함) — GLSL 과 동일 공식
  G.skyHorizonColor = function (sunY, out) {
    const day = G.smoothstep(-0.18, 0.25, sunY);
    const sunset = G.smoothstep(-0.22, 0.02, sunY) * (1 - G.smoothstep(0.02, 0.38, sunY));
    const r = G.lerp(0.010, 0.46, day), g = G.lerp(0.016, 0.62, day), b = G.lerp(0.03, 0.82, day);
    const k = sunset * 0.35;
    out.setRGB(G.lerp(r, 1.0 * (0.4 + day), k), G.lerp(g, 0.38 * (0.4 + day), k), G.lerp(b, 0.12 * (0.4 + day), k));
    return out;
  };
})();
