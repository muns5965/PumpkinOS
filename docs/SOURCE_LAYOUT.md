# 소스 구분

원본 [zenibako/PumpkinOS](https://github.com/zenibako/PumpkinOS) 위에 얹은 변경을 네 갈래로 나눈 목록입니다.
기준: 원본 `f9760abd`와 `korean-cp949` 비교 (2027-01-01). 원본 파일 31개 수정, 나머지는 새 파일.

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

- 커밋 제목 앞에 `[공통]`, `[한글]`, `[추가]`, `[빌드]` 중 하나를 붙입니다.
- 한 커밋에는 한 갈래만 담습니다.
- 추가 기능은 `src/ext/`나 `tools/`의 새 파일에 두고, 원본 파일에는 연결 코드만 넣습니다.
- 원본과의 충돌은 `Upstream check` 작업으로 계속 확인합니다.
