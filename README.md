# PumpkinOS 안드로이드 (한글판)

팜 ROM 없이 팜 OS 앱(PRC)을 안드로이드에서 실행하는 앱입니다. CJKOS 없이 안드로이드 키보드로 한글을 입력합니다.

PumpkinOS를 다시 구현한 [migueletto/PumpkinOS](https://github.com/migueletto/PumpkinOS)와 그 안드로이드판 [zenibako/PumpkinOS](https://github.com/zenibako/PumpkinOS)를 바탕으로 합니다. 원본 설명은 [docs/README_original.md](docs/README_original.md)에 그대로 옮겼습니다.

개발 중인 시험판입니다. 모든 팜 앱이 동작하지는 않습니다.

**한글판 소스는 [`korean-cp949` 브랜치](https://github.com/muns5965/PumpkinOS/tree/korean-cp949)에 있습니다.**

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

## 라이선스

GPL v3입니다. 구성 요소와 글꼴(SIL OFL 1.1)의 라이선스는 [licenses/](https://github.com/muns5965/PumpkinOS/tree/korean-cp949/licenses)에 있습니다.
