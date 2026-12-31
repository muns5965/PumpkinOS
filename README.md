# PumpkinOS 안드로이드 (한글판)

팜 ROM 없이 팜 OS 앱(PRC)을 안드로이드에서 실행하는 앱입니다. CJKOS 없이 안드로이드 키보드로 한글을 입력합니다.

팜 OS를 다시 구현한 [migueletto/PumpkinOS](https://github.com/migueletto/PumpkinOS)와 그 안드로이드판 [zenibako/PumpkinOS](https://github.com/zenibako/PumpkinOS)를 바탕으로 합니다. 원본 설명은 [docs/README_original.md](docs/README_original.md)에 그대로 옮겼습니다.

개발 중인 시험판입니다. 모든 팜 앱이 동작하지는 않습니다.

## 화면

| 런처 | 메모 (기본 글꼴) | 메모 (큰 글꼴) | 메모 목록 |
|---|---|---|---|
| ![런처](docs/screenshots/launcher.png) | ![메모 기본 글꼴](docs/screenshots/memo.png) | ![메모 큰 글꼴](docs/screenshots/memo_large.png) | ![메모 목록](docs/screenshots/memo_list.png) |

PC(Linux) 빌드를 휴대폰과 같은 화면 배치로 실행해 찍은 것입니다.

## 원본 대비 변경 사항

기준은 [zenibako/PumpkinOS `f9760ab`](https://github.com/zenibako/PumpkinOS/commit/f9760abd287b409c962ce74c7b2b5a11e179f759) (2026-12-17, 앱 버전 0.1)이고, 이 저장소의 앱 버전은 0.5입니다. 버전별 내용은 [변경 이력](#변경-이력)에 있습니다.

| 구분 | 변경 내용 |
|---|---|
| 한글 | CP949 표시·저장, 안드로이드 키보드 조합 입력, 휴대폰 언어와 관계없이 동작 |
| 글꼴 | 한글 16px·12px·20px·24px 글꼴 추가, 글꼴 선택창에 일반 큰 글꼴 추가, 글꼴을 바꾸면 입력란 다시 그리기 |
| 키보드 | 방향키와 붙여넣기 지원, 키보드가 열리면 화면을 위로 이동 |
| 화면 | 전자잉크용 4단계 회색에서 전체 컬러로 변경, 화면 주변 깜박임 수정, 독 아이콘 원래 색, 시작 직후 첫 화면이 나올 때까지 검게 가림 |
| 조작 | 입력 영역의 `←` 버튼, 뒤로 가기 두 번으로 종료, 누른 채 움직이면 펜 위치를 앱에 계속 전달 |
| 속도 | 그린 부분만 화면에 복사, 입력란 스크롤은 남는 줄을 옮기고 새 줄만 그림 |
| 네트워크 | 1초 이상 대기 시간 오류 수정, 팜 앱용 `SslLib` (HTTPS, [Mbed TLS](https://github.com/Mbed-TLS/mbedtls) 4.1) 추가. 인증서와 서버 이름을 항상 검증 |
| 설치·업데이트 | 고정 서명 키, 빌드마다 버전 표시 |
| 관리 | APK 자동 빌드, PC·에뮬레이터 시험, 원본 병합 확인 |

PRC·PDB 열기/공유 설치와 음량 버튼 스크롤은 원본에 있던 기능입니다.

## 변경 이력

앱 버전은 `0.5-커밋번호` 형식으로 표시됩니다.

### 0.5 (2026-12-31)

- 팜 앱용 사진 라이브러리 `ImgLib` 추가: 사진 파일을 해독해 지정한 폭 이하로 그립니다(비율 유지, RGB565). 해독한 사진은 팜 메모리 밖에 둡니다. 호출 방법은 [`src/ext/imglib.h`](src/ext/imglib.h)에 있습니다
- 사진 해독은 Android의 `AImageDecoder`(JPEG·PNG·GIF·WebP·BMP, 움직이는 사진은 첫 장)를 사용하므로 **Android 11 이상**이 필요합니다. 그 아래 버전에서는 `ImgLib` 해독만 실패합니다(Android 8~10 기기 확인은 하지 않았습니다)

### 0.4 (2026-12-31)

- 글꼴 선택창에 일반 큰 글꼴 버튼 추가(7개 → 8개). 영문은 기존 일반 큰 글꼴, 한글은 Pumpkin Hangul 24px(Neo둥근모 바탕, 시험 중)입니다.
- 굵은 큰 글꼴(한글 20px)은 그대로입니다.

### 0.3 (2026-12-31)

- 입력 영역의 `[K]` 버튼 옆에 공용 뒤로 가기 `←` 버튼 추가. 누른 자리에서 떼면 앱에 가상 키 `0x1B00`을 한 번 보냅니다. 이 키를 처리하는 앱에서만 동작하고, 처리하지 않는 앱에서는 아무 일도 없습니다. Shift 표시는 오른쪽 칸으로 옮겼습니다.

### 0.2 (2026-12-27 ~ 12-31)

12-31

- 시작 직후 첫 화면이 나올 때까지 검게 가림
- 누른 채 움직이면 펜 위치를 앱에 계속 전달
- 그린 부분만 화면에 복사, 입력란 스크롤 속도 개선

12-30

- 팜 앱용 `SslLib` (HTTPS) 추가
- 1초 이상 네트워크 대기 시간 오류 수정
- 한 줄 입력란을 누르면 키보드 열기, 글자를 선택한 뒤에는 열지 않기

12-28

- 큰 글꼴(한글 20px) 추가

12-27

- CP949 한글 표시·저장, 안드로이드 키보드 입력
- 전체 컬러 화면, 화면 주변 깜박임 수정
- 뒤로 가기 두 번으로 종료
- 작은 글꼴(MGalmuri 12px), 고정 서명 키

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
| 앱 안에서 이전으로 | 입력 영역의 `←` (지원하는 앱만) |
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
| 일반 큰 글꼴 | Pumpkin Hangul 24px (Neo둥근모 바탕, KS X 1001 2,350자, 시험 중) |
| 굵은 큰 글꼴 | Pumpkin Hangul 20px (MGalmuri15 바탕, KS X 1001 2,350자, 다듬는 중) |

## 안드로이드용 빌드

Android SDK와 NDK, Java 17 이상, make, curl이 필요합니다.

```sh
./build_android.sh           # android/app/build/outputs/apk/debug/app-debug.apk
./build_android.sh install   # 빌드한 뒤 연결된 기기에 설치
```

`korean-cp949` 브랜치에 올리면 GitHub Actions가 빌드와 시험을 하고, 저장소 Secrets의 키로 서명합니다. 포크에서는 자신의 키가 필요합니다([android/sign.sh](android/sign.sh)).

PC(Linux, Windows)용 빌드는 [원본 설명](docs/README_original.md#building)을 참고하세요.

## 라이선스

GPL v3입니다. 구성 요소와 글꼴(SIL OFL 1.1)의 라이선스는 [licenses/](licenses/)에 있습니다.
