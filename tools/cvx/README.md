# CellVic applications (.cvx) on Palm OS — prototype

CellVic OS was a Korean PDA system (JTEL, about 1999–2001). Its applications are
68000 programs with an API much like that of Palm OS. This tool wraps one into a
Palm application; PumpkinOS itself is not changed.

    ./build.sh app.cvx out.prc      # needs m68k-linux-gnu-gcc, python3

No CellVic SDK, firmware or application is included here or needed to build.
Bring your own `.cvx`, and do not publish the resulting `.prc`: it contains it.

## How it works

* `cvx2prc.py` takes the a.out program, its relocation records and the form
  resource out of the `.cvx` and stores them as resources of a PRC.
* `runtime.c` relocates the program on the heap, redirects its system call
  stubs (`moveq #n,d0; trap #1..7`) to C functions and calls its `AppMain`.

## 앱별 호환성

2027-01-01, 모듈 버전 3, PumpkinOS PC 빌드에서 22개 파일을 다시 변환·실행한 결과입니다.
"조작 확인"은 첫 화면 이후를 PC에서 시험한 범위이며, 휴대폰 시험 결과는 아닙니다.
이름과 버전은 `.cvx` 머리말의 값입니다.

| 앱 | 버전 | 변환 | 첫 화면 | 조작 확인 |
|---|---|---|---|---|
| 오목 | 1.0 | O | 정상 | 착수, 컴퓨터 승리 알림 |
| PHARAOH | 1.0.R3 | O | 정상 | 레벨 0 선택 창의 OK·취소 |
| Vexed | 1.05 | O | 정상 | 블록 이동 |
| SUDOKU | 1.0 | O | 정상 | 칸·숫자 버튼 입력 |
| 체스 | 0.1 | O | 정상 | 한 수와 응수 |
| 2인용장기판 | 0.85 | O | 정상 | 시작, 졸 이동 |
| Freecell | 2.1p2 | O | 정상 | 새 게임 배치 (카드 이동 미시험) |
| 사천성 | 1.0 | O | 정상 | 타일 표시 (짝 맞추기 미시험) |
| 부루마불 4XG | 1.0C 4XG | O | 정상 | 미시험 |
| 알바가자! | 2.0 | O | 정상 | 미시험 |
| 탁상시계 | 1.0 | O | 정상 | 미시험 |
| ARAM | 1.3 | O | 설정 화면 | 미시험 (알람 없음) |
| 메모장PLUS | 1.0 | O | 정상 | 등록·수정·삭제, 재실행 유지 |
| 독서기록 | 1.0 | O | 정상 | 등록·수정·삭제, 재실행 유지 |
| 금전출납부 | 1.5 정식 | O | 정상 | 등록·수정·삭제, 재실행 유지 |
| 지하철PLUS | 1.9 | O | 노선도 | 미시험 |
| MY D@YS | 1.1 | O | **초기화 오류** (빈 저장소) | - |
| 피그뷰 | 1.21 | O | **정보 테이블 작성 오류** | - |
| ACON | 1.0 | O | **검은 화면** | - |
| 고도리 | 1.0 | O | O (새 APK 필요) | 패 돌리기, 카드 내기, 점수 화면, 홈 복귀 (PC) |
| 퍼즐버블 | 1.0 | O | O | 타이틀, 라운드 1, 발사 (PC) |
| 다이어리 | - | O | 정상 (모듈 19) | 등록·수정·삭제, 재실행 유지, 전체 보호·해제 (PC) |
| UTF8 FontLib | 0.21 | **X** (프로그램이 너무 큼) | - | - |

## 지원되지 않는 기능

- 효과음, 알람 (`SoundOn`, `SoundOff`, `SetAlarm`, `AlarmSoundOn`)
- `비분류` 분류는 MemoDB에서 목록에 없는 특수 분류로 답합니다 (다이어리 동작에서 추정, 실기 미확인)
- 도움말·정보 창 (`ShowHelpMessage`, `ShowAbout`)
- 적외선 전송, 다른 앱 호출, 암호 상자, 전원·시스템 도구
- 화면 직접 접근과 일부 그리기 (`GetScreenMem`, `LCDPutChar`, `DrawArc`, `DrawVector`)
- CVD 내보내기, 공유 라이브러리, 네트워크, 목록 컴포넌트, 여러 줄 입력칸

### 앱별 미구현 호출

프로그램 코드에서 참조하지만 실행기에 없는 호출입니다. 참조한다고 해서 반드시 실행되는 것은
아니며, 구현된 호출도 동작이 기기와 다를 수 있습니다. 번호만 있는 것은 이름을 확인하지 못한 호출입니다.

| 앱 | 미구현 호출 |
|---|---|
| 오목 | ShowHelpMessage, SoundOn |
| PHARAOH | ShowAbout, ShowHelpMessage, SoundOff, GetSysUID, AlarmSoundOn |
| Vexed | ShowAbout, ShowHelpMessage |
| SUDOKU | 0x0254, ShowAbout, ShowHelpMessage |
| 체스 | ShowAbout, ShowHelpMessage, AlarmSoundOn |
| 2인용장기판 | ShowAbout, ShowHelpMessage |
| Freecell | ExchangeRec, DrawArc, DrawVector, 0x0458, 0x0459, ShowAbout, ShowHelpMessage, SoundOn |
| 사천성 | 없음 |
| 부루마불 4XG | TableSetLoadCallback, ShowAbout, FormSetTitle, Mfabs, SystemToolEnable, SystemToolDisable, ShowHelpMessage, UseNilEvent |
| 알바가자! | ExchangeRec, DrawArc, DrawVector, 0x0458, 0x0459, ShowHelpMessage, SoundOn, SoundOff, GetSysUID |
| 탁상시계 | PowerCtrlEnable, PowerCtrlDisable, ShowHelpMessage |
| ARAM | 0x0257, 0x0258, 0x0259, 0x042c, 0x042e, 0x042f, 0x0441, 0x0442, 0x0443, 0x0444, 0x044d, 0x0473, 0x0474, 0x0475, TotalDBUsed, TotalDBSize, GetAppInfoWithAID, SetAppAlert, KillAppAlert, IsLcdDeviceOn, FormSetTitle, GetSysValue, ShowHelpMessage, RequestToApplication, SoundOff, GetSysUID |
| 메모장PLUS | ComponentEventHandler, GRPutDefaultBitmap, 0x042c, 0x042e, 0x042f, GetAppInfoWithAID, GetOrgAppID, IrSendDBRecords, GetAddrInfo, GetPWBoxDo, ShowHelpMessage, RequestToApplication, ChangeToApplication |
| 독서기록 | 0x044d, TotalDBUsed, TotalDBSize, GetAppInfoWithAID, GetOrgAppID, ShowHelpMessage, RequestToApplication |
| 금전출납부 | 0x044d, 0x045c, TotalDBUsed, TotalDBSize, GetAppInfoWithAID, GetSystemToolStatus, GetOrgAppID, FormSetTitle, IrSendDBRecords, SystemToolEnable, SystemToolDisable, GetAddrInfo, ShowHelpMessage, RequestToApplication, ChangeToApplication |
| 지하철PLUS | GetAppInfoWithAID, SystemToolEnable, SystemToolDisable, ShowHelpMessage, ChangeToApplication |
| MY D@YS | GetScreenMem, ButtonGroupSetMultiSelectMode, ComponentEventHandler, GRPutDefaultBitmap, 0x042c, 0x042e, 0x042f, EventPutKeyboardEvent, DBMGetCompInfoCats, GetAppInfoWithAID, GetOrgAppID, FMTruncateString_NoWR, FontShrinkDrawString_NoWR, DBMMoveCategory, FormSetTitle, FMGetStringHeight, IrSendDBRecords, GetAddrInfo, GetPWBoxDo, ShowHelpMessage, RequestToApplication, ChangeToApplication, SetAlarm, SoundOff, LunarToSolarDay, AlarmSoundOn |
| 피그뷰 | GetScreenMem, GetDisplayX, GetLogicalY, LCDPutChar, 0x0460, 0x0461, 0x0462, FindLibrary, FMGetStringHeight, FMGetCursorPos, SystemToolEnable, SystemToolDisable, GetPWBoxDo, GetPasswordStatus, ShowHelpMessage, RequestToApplication, ChangeToApplication, GetSecShowMode |
| ACON | 0x044d, TotalDBUsed, TotalDBSize, GetAppInfoWithAID, GetSystemToolStatus, GetOrgAppID, FormSetTitle, SystemToolEnable, ShowHelpMessage, GetSysOwner |
| 고도리 | GetSystemToolStatus, SystemToolEnable, SystemToolDisable |
| 퍼즐버블 | 0x045c, Mpow, SystemToolEnable, SystemToolDisable, SoundOn |
| 다이어리 | - | O | 정상 (모듈 19) | 등록·수정·삭제, 재실행 유지, 전체 보호·해제 (PC) |
| UTF8 FontLib | ChangeToApplication |

## Forms, dialogs and input

Dialog boxes (resource type 52) are laid out like forms (type 50). Forms are
copied to RAM so that a program can write into its components. Buttons, check
boxes, tables with their draw callback, scroll bars and one-line fields are
drawn and take taps; fields take Korean (CP949) from the system keyboard. Not
The menu button of the system
opens the application's menu (resource type 51); an item arrives as
MENUSELECTEVENT. Message boxes have OK, OK/cancel or yes/no buttons. Not
there: list components, fields of several lines. A light grey
rectangle over text (the highlight of a row) is shown as a frame.

Borders follow the BorderStyle of a component (dotted, rounded), fields have a
dotted line under each line and dialog titles are white on black.

Active areas (ActiveAreaEnable and the touch down/up events) and the pen
events of pictures are there, for key pads drawn by the application. Message
boxes, lists, menus and dialogs give back the screen as it was under them.

## Screen switching and time

`ChangeWindow` sends pictures and filled rectangles to the application's 4 bit
buffer; lines, shapes and text are not drawn there. The units of
`RefTimeRead` (milliseconds) and `RefFineTimeRead` (microseconds) are
assumptions, the SDK headers do not say.

## Databases

- `MemoDB`, built into the device, is made empty (text and date, both strings)
  when a program first asks for it, in that program's own database; programs do
  not share it.
- The database is closed after every change. PumpkinOS saves the next record
  number only at close; without this, a program ended by the system could lose a
  record to a new one at the next start.
- `FMSetFont(0)` selects a small 3x5 font of our own (ASCII, small letters shown
  as capitals). Other font numbers use the system font.

`cvdb.c` keeps the DBM calls in one Palm database for each application
(`CvDB_` and its id), so tables, categories and records last. The format has a
version number; a database of another version is left alone. A call that is not
there, or a write that fails, returns an error and never success.

- At most 4 open scans, as in the SDK. A record is deleted for good whatever
  the kind of deletion asked for. Dropping a category keeps its records, in
  category 0.
- Applications do not see each other's tables.
- While AppMain(REQ_INITDB) runs, every database call fails: tables are made at
  the normal start.
- Not there: field changes of a table, index scans, record status, sync, the
  list of tables.

`test/run.sh` runs a CellVic program of its own twice over one store: add,
change and delete, Korean strings, order, categories, errors, what is there
after it is closed from outside, and that a second id sees none of it. A full
storage is not tried.

## Kana and posted keys

The Korean fonts have no kana, so the runtime draws CP949 hiragana and katakana
from PumpkinOS's Japanese font (`kana.h`, made by `mkkana.py`). Keys which a
program posts itself (KEYBOARDEVENT through EventPut, as the memo pad's kana
keyboard does) go to the field which has the keys.

## Saved state and diagnostics

* `GetAppStatusInfo` / `SetAppStatusInfo` keep the two blocks of an application
  in the unsaved preferences. Saving and reading back has not been tried yet.
* Every call which is not implemented returns 0 and is written once to a memo,
  "CellVic 진단: <name>", as a hexadecimal number (trap, then call number). The
  memo is rewritten on the next run.

## Data files

`./build.sh app.cvx out.prc data.cvd ...` puts CVD files into the PRC. Each is
one table, made in the program's database when it first runs; a table which is
there is left alone. Number fields are taken to be little endian (not tried: the
one file tried has only text and blobs). Index scans are still missing, which
the transfer information of the subway map needs.

Not done: CVD export, shared libraries, sound, network,
several component types. The thick lines between the 3x3 sudoku boxes are
drawn by the runtime, not by the application's form.

Pictures of buttons and canvases (resource type 55: width and height at 8 and
10, one bit a pixel from byte 24, rows not padded; those marked "CellVic99b" at
24 have 4 bits a pixel from byte 38, shown black from grey 8 on) are drawn with the form. As a
CellVic keeps a program in memory, `AppMain` is first called with REQ_INITDB and
then with NORMAL_START; without that the puzzle had no first level.

The lunar calendar of `SolarToLunarDay` is a table for 1999 to 2049 in
`lunar.h`, written by `mklunar.py` from the korean_lunar_calendar package.

## CellVic module (add-on for PumpkinOS)

`module/build.sh` makes `CellVic.prc`: the converter (the same conversion as
`cvx2prc.py`, as a 68K program), the runtime and the colours. `build_android.sh`
bundles it in the APK.

- Share a `.cvx` (or `.cvd`) with PumpkinOS. The module makes the Palm
  application and says how it went. A new file replaces the kept one, and a new
  application the old one, only once it is complete: after a failure the old
  application and the old file are still there. Records are in databases of
  their own.
- To upgrade the module alone, raise the default `VERSION` in `module/build.sh`
  (commit it: the APK is built with it), build, and share the new
  `CellVic.prc`. The applications are made again from the kept files. An older
  module bundled with a later APK does not replace a newer one.
- `CELLVIC_CFLAGS=-DFAULT_PUT` (storage full) and `-DFAULT_KILL` (stopped
  while replacing) make builds for testing those failures.
