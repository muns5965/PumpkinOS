# PumpkinOS 안드로이드 (한글판)

팜 ROM 없이 팜 OS 앱(PRC)을 안드로이드에서 실행하는 앱입니다. CJKOS 없이 안드로이드 키보드로 한글을 입력합니다.

PumpkinOS를 다시 구현한 [migueletto/PumpkinOS](https://github.com/migueletto/PumpkinOS)와 그 안드로이드판 [zenibako/PumpkinOS](https://github.com/zenibako/PumpkinOS)를 바탕으로 합니다. 원본 설명은 [docs/README_original.md](docs/README_original.md)에 그대로 옮겼습니다.

개발 중인 시험판입니다. 모든 팜 앱이 동작하지는 않습니다.

**한글판 소스는 [`korean-cp949` 브랜치](https://github.com/muns5965/PumpkinOS/tree/korean-cp949)에 있습니다.**

## 화면

| 런처 | 메모 (기본 글꼴) | 메모 (큰 글꼴) | 메모 목록 |
|---|---|---|---|
| ![런처](docs/screenshots/launcher.png) | ![메모 기본 글꼴](docs/screenshots/memo.png) | ![메모 큰 글꼴](docs/screenshots/memo_large.png) | ![메모 목록](docs/screenshots/memo_list.png) |

PC(Linux) 빌드를 휴대폰과 같은 화면 배치로 실행해 찍은 것입니다.

## 원본 대비 변경 사항

기준은 [zenibako/PumpkinOS `f9760ab`](https://github.com/zenibako/PumpkinOS/commit/f9760abd287b409c962ce74c7b2b5a11e179f759) (2026-12-17, 앱 버전 0.1)이고, 이 저장소의 앱 버전은 0.2입니다.

| 구분 | 변경 내용 |
|---|---|
| 한글 | CP949 표시·저장, 안드로이드 키보드 조합 입력, 휴대폰 언어와 관계없이 동작 |
| 글꼴 | 한글 16px·12px·20px 글꼴 추가, 글꼴을 바꾸면 입력란 다시 그리기 |
| 키보드 | 방향키와 붙여넣기 지원, 키보드가 열리면 화면을 위로 이동 |
| 화면 | 전자잉크용 4단계 회색에서 전체 컬러로 변경, 화면 주변 깜박임 수정, 독 아이콘 원래 색 |
| 조작 | 뒤로 가기 두 번으로 종료 |
| 설치·업데이트 | 고정 서명 키, 빌드마다 버전 표시 |
| 관리 | APK 자동 빌드, PC·에뮬레이터 시험, 원본 병합 확인 |

PRC·PDB 열기/공유 설치와 음량 버튼 스크롤은 원본에 있던 기능입니다.

## 요구 사항

- 안드로이드 8.0 이상
- 64비트 ARM(arm64-v8a) 기기

## 설치

1. [Actions의 Android APK](https://github.com/muns5965/PumpkinOS/actions/workflows/android.yml?query=branch%3Akorean-cp949)에서 성공한 최근 실행을 엽니다. (GitHub 로그인 필요)
2. `PumpkinOS-debug-apk`를 내려받아 압축을 풀고 APK를 설치합니다.

업데이트할 때는 앱을 지우지 말고 덮어 설치하세요. 지우면 메모와 설치한 팜 앱도 함께 지워집니다.

## 사용법

| 하려는 일 | 방법 |
|---|---|
| PRC·PDB 설치 | 파일을 "다른 앱으로 열기" 또는 "공유"로 PumpkinOS에 보내기 |
| 팜 Home 버튼 | 뒤로 가기 한 번 |
| 앱 종료 | 뒤로 가기 두 번 (2초 안에) |
| 팜 위·아래 버튼 | 음량 버튼 |

## 한글

- 휴대폰 언어 설정과 관계없이 안드로이드 키보드로 입력합니다.
- 팜 앱에는 CP949로 저장합니다.
- 글꼴

| 용도 | 글꼴 |
|---|---|
| 기본 | Neo둥근모 16px |
| 작은 글꼴 선택 | MGalmuri 12px |
| 큰 글꼴 | Pumpkin Hangul 20px (MGalmuri15 바탕, KS X 1001 2,350자, 다듬는 중) |

## 안드로이드용 빌드

Android SDK와 NDK, Java 17 이상, make, curl이 필요합니다.

```sh
git checkout korean-cp949
./build_android.sh           # android/app/build/outputs/apk/debug/app-debug.apk
./build_android.sh install   # 빌드한 뒤 연결된 기기에 설치
```

`korean-cp949` 브랜치에 올리면 GitHub Actions가 빌드와 시험을 하고, 저장소 Secrets의 키로 서명합니다. 포크에서는 자신의 키가 필요합니다([android/sign.sh](https://github.com/muns5965/PumpkinOS/blob/korean-cp949/android/sign.sh)).

PC(Linux, Windows)용 빌드는 [원본 설명](docs/README_original.md#building)을 참고하세요.

## 셀빅 앱 지원 (시험)

한국 PDA 운영체제 셀빅의 앱(CVX)을 팜 앱으로 바꿔 실행하는 기능을 [`cellvic-proto`](https://github.com/muns5965/PumpkinOS/tree/cellvic-proto) 브랜치에서 개발하고 있습니다. `main`에는 아직 들어 있지 않고, 모든 앱이 동작하지는 않습니다.

- [앱별 호환성 및 지원되지 않는 기능](https://github.com/muns5965/PumpkinOS/blob/cellvic-proto/tools/cvx/README.md#앱별-호환성)

## 라이선스

GPL v3입니다. 구성 요소와 글꼴(SIL OFL 1.1)의 라이선스는 [licenses/](https://github.com/muns5965/PumpkinOS/tree/korean-cp949/licenses)에 있습니다.
