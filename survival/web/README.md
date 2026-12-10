# 표류 (ADRIFT)

남태평양의 무인도에 추락한 생존자의 이야기를 다룬 1인칭 3D 생존 게임.

## 실행
`index.html`을 더블클릭하세요 (Chrome / Edge 권장). 설치나 서버, 인터넷이 필요 없습니다.

개발용 바로가기: `index.html#dev=9` 는 메뉴와 컷신을 건너뛰고 오전 9시에 바로 시작합니다.

## 구조
```
lib/three.min.js        Three.js r159 (로컬, 오프라인 실행용)
css/style.css           HUD · 메뉴 · 컷신 UI
js/core/                노이즈, 절차적 텍스처, 절차적 사운드
js/world/               하늘, 지형, 바다, 식생, 잔해/소품, 낮밤 환경
js/game/                플레이어, 생존 수치, 상호작용
js/ui/hud.js            HUD
js/story/cutscene.js    컷신 엔진 (카메라 샷, 자막, 페이드, 레터박스)
js/story/chapter1.js    1장 오프닝 스크립트
js/main.js              진입점, 게임 상태, 메인 루프
```

스크립트는 ES 모듈이 아니라 일반 `<script>` 태그로 불러옵니다. 브라우저가 `file://` 경로에서 모듈 로딩을 막기 때문입니다.
