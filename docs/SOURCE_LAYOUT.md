# 소스 구분

원본 [zenibako/PumpkinOS](https://github.com/zenibako/PumpkinOS) 위에 얹은 변경을 네 갈래로 나눈 목록입니다.
기준: 원본 `f9760abd`와 `korean-cp949` 비교 (2027-01-01). 원본 파일 32개 수정, 새 파일 69개.

| 원본 SHA | 의미 |
|---|---|
| `f9760abd` | 현재 통합된 원본 |
| `c556797` | 2027-01-01에 확인한 원본 최신 (아직 통합 안 함) |

브랜치는 `korean-cp949` 하나로 두고, 갈래는 폴더와 커밋 제목으로 구분합니다.

## 1. 공통 수정 (언어와 무관한 버그·동작·속도)

| 내용 | 원본 파일 |
|---|---|
| 꺼진 상태에서 파일을 설치하면 홈 화면이 비는 문제 | `src/Launcher/Launcher.c` |
| 1초 이상 네트워크 시간 제한 | `src/libpit/sys.c` |
| 펜 따라가기, 그리기·스크롤 속도 | `pumpkin.c`, `Window.c`, `Event.c`, `Field.c` |
| 화면 깜빡임, 첫 화면 가리개, 입력 영역의 뒤로 화살표 | `liblsdl2.c`, `dia.c`, `pumpkin.c`, `pwindow.h` |
| 한 줄 입력칸을 누르면 자판 열기 | `Field.c`, `pumpkin.c`, `dia.c`, `liblsdl2.c` |
| 안드로이드 기본 컬러 | `script/pumpkin_android.lua` |

앞의 두 줄은 원본 코드의 문제로, 원본에 제안할 수 있는 후보입니다.

## 2. 한글

- 새 파일: `src/Korean/`, `src/BOOT/galmuri12_*.txt`, `src/ext/hostkey.*`, `src/ext/mbcs.*`, `licenses/`의 글꼴 라이선스
- 원본 파일: `TextMgr.c`, `Font.c`, `language.c/h`, `Font.h`, `FontSelect.c`, `Widgets.c`, `boot.rcp`,
  `Window.c`, `Field.c`, `Event.c`, `pumpkin.c/h`, `liblsdl2.c`, `libos.c`, `Launcher.c`(작업 언어 유지),
  `pumpkin_android.lua`(`text_language`)

## 3. 추가 기능

| 기능 | 새 파일 | 원본에 연결한 곳 |
|---|---|---|
| HTTPS (SslLib) | `src/ext/ssllib*`, `ptls.*`, `script/mbedtls.sh` | `SystemMgr.c`, `NetMgr.c`, `systrap.c`, `emupalmos.c`, `syslibs.h`, `Makefile`, `build_android.sh` |
| 사진 (ImgLib) | `src/ext/imglib.*`, `imgdecode.*`, `PhoneExtras.java` | `SystemMgr.c`, `systrap.c`, `emupalmos.c`, `syslibs.h` |
| 셀빅 시험판 | `tools/cvx/` (`cellvic-proto` 브랜치에만 있음) | 없음 |

## 4. 빌드·시험·문서

`.github/`, `tests/`, `docs/`, `android/`의 서명 관련 파일, `build.gradle`, `README.md`

## 앞으로의 규칙 (제안)

커밋 제목 앞에 다음 태그를 붙입니다. 기존 커밋 이력은 다시 쓰지 않습니다.

| 태그 | 대상 |
|---|---|
| `[공통]` | 원본에 기여할 수 있는 독립적인 수정 |
| `[한글]` | CP949, 폰트, IME |
| `[추가][TLS]` | HTTPS |
| `[추가][IMG]` | 이미지 해독·표시 |
| `[추가][UI]` | 뒤로 가기 등 편의 기능 |
| `[추가][CELLVIC]` | 셀빅 호환 |
| `[빌드]` | CI, APK, 시험 |
| `[문서]` | 개발 기록, 소스 분류 |

- 한 커밋에는 한 갈래만 담습니다.
- 추가 기능은 `src/ext/`나 `tools/`의 새 파일에 두고, 원본 파일에는 연결 코드만 넣습니다.
- 원본을 합치기 전과 후에 회귀 시험을 합니다.
- 셀빅은 안정화될 때까지 `cellvic-proto`에 둡니다. OS 코드를 바꾸지 않으므로 켜고 끄는 옵션은 두지 않습니다.
- APK 서명과 사용자 데이터 호환성을 유지합니다.
- 원본의 자동화 파일(`.github/`)은 내용을 검토한 뒤에 합칩니다.

## 원본 동기화 상태 (2027-01-01)

- `main`은 원본 동기화 전용이 아닙니다. 원본에 없는 README 커밋 2개가 있고, 원본의 새 커밋 2개는 없습니다.
  GitHub 첫 화면이므로 그대로 두고, 원본 비교는 zenibako 저장소를 직접 기준으로 합니다.
- `Upstream check`의 주간 예약 실행은 지금 동작하지 않습니다. `upstream.yml`이 기본 브랜치 `main`에 없기 때문이며,
  `korean-cp949`에 올릴 때만 실행됩니다.
- `c556797`까지의 원본 변경은 새 파일 3개뿐이고 앱 코드 변경은 없습니다.

| 원본의 새 파일 | 통합 의견 |
|---|---|
| `.github/workflows/ci.yml` | 기존 CI와 비교한 뒤 판단 |
| `.github/workflows/claude.yml` | 필요할 때만 도입 |
| `.github/workflows/merge-decision.yml` | 당분간 제외 |
