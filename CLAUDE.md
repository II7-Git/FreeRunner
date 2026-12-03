# FreeRunner - Claude Code Guidelines (Unreal Engine 5.9)

## 0. 프로젝트 개요 (고정 전제)
- **엔진 버전: Unreal Engine 5.9 고정.** `.uproject`의 `EngineAssociation`은 `"5.9"`이며, 엔진 업그레이드는 사용자 지시 없이 절대 하지 않는다. 다른 버전 전용 API나 문서를 근거로 코드를 작성하지 않는다.
  - 프로젝트는 Fab의 **Game Animation Sample(GASP) 5.8**로 만든 뒤 5.9로 올렸다. 5.8 원본 백업은 `D:\UnrealProject\_Backup\FreeRunner_UE5.8`에 있다.
- **장르:** 현대식 건물 옥상을 달리는 3인칭 파쿠르 러닝 게임. **이동·파쿠르의 손맛이 프로젝트의 핵심**이다. 세부 기획은 아래 참고 문서를 따른다.
- **기반 캐릭터:** GASP의 모션 매칭(PoseSearch) + Chooser + Traversal(허들·볼트·맨틀) 캐릭터를 기반으로 확장한다. (6장 참고)
- **싱글플레이 전용:** 멀티플레이/네트워크 기능은 사용하지 않는다. (8장 참고)
- **게임 모듈:** `FreeRunner` (Runtime). API 매크로는 `FREERUNNER_API`.

### 참고 문서
- **기획서: `Docs/GameDesign.md`** (아직 없음, 기획을 정하면 사용자와 함께 작성) — 게임 구조, 파쿠르 동작 목록, 맵 구성, 게임 루프 등 모든 기획 결정의 기준이다.
  - 기획과 관련된 판단이 필요하면 이 문서를 먼저 읽는다.
  - 문서에 없거나 "미정"인 항목은 임의로 정하지 않고 사용자에게 묻는다.
  - 기획 변경은 사용자 승인 후에만 이 문서에 반영한다. CLAUDE.md에는 기획 내용을 적지 않는다.
- **진행 현황: `Docs/Progress.md`** (Git 미추적, 로컬 전용) — 완료·진행 중·다음 작업, 생성된 클래스와 에셋 목록, 작업 환경 노하우.
  - **새 대화를 시작하면 작업 전에 이 문서를 먼저 읽고 현재 상태를 파악한다.**
  - 기능 단위 작업이 끝날 때마다 이 문서를 갱신한다.

---

## 1. 핵심 워크플로우: 설계 승인 게이트 (Human-in-the-Loop)
코드 작성 및 리팩토링 전, 다음에 해당하는 **중요한 게임 설계 및 아키텍처 결정**이 필요하면 **임의로 구현하지 말고 반드시 작업을 멈춘 뒤 사용자에게 먼저 질문하고 승인을 받는다.**

- **아키텍처 및 프레임워크:** `GameMode`, `PlayerController`, `PlayerState`, `Pawn/Character` 간 역할 분담, 모듈형 컴포넌트(`ActorComponent`) 구조 설계
- **이동·파쿠르 구조:** GASP 캐릭터를 C++로 감쌀지 BP를 복제해 확장할지, 이동 방식(`CharacterMovementComponent` / `Mover`) 선택, Traversal 판정 방식(가장자리 컴포넌트 / 트레이스 기반), 새 파쿠르 동작(벽 달리기·슬라이딩·매달리기 등)의 상태 관리 방식
- **데이터 흐름:** 서브시스템(`UGameInstanceSubsystem`, `UWorldSubsystem` 등) 도입, 델리게이트 연동 구조, DataAsset/DataTable 스키마
- **구현 방식 분기:** C++ 로직과 블루프린트(`UFUNCTION`, `UPROPERTY`) 노출 경계 설정
- **샘플 에셋 처리:** GASP 샘플 에셋·BP의 이름 변경·삭제·직접 수정 (9장 참고)

**질문 방식:** 직면한 과제 요약 -> 선택지(2~3개)와 장단점 -> 추천 방향 제시 후 대기

**설계 선행 (기능 구현·리팩토링 공통):** 바로 구현 코드를 작성하지 않고, 먼저 다음 세 가지를 요약해 승인을 받은 뒤 구현한다. (12장 지침 기준)
1. 아키텍처 및 데이터 레이아웃 (클래스·컴포넌트 배치, 소유 관계, 데이터가 어떤 컨테이너에 어떻게 놓이는지)
2. 핵심 인터페이스 초안 (공개 함수·델리게이트·UPROPERTY 시그니처)
3. 성능 병목과 엣지 케이스 대응 방안 (Hot Path 할당, 탐색 복잡도, 12-4의 상황별 정리)
- 오타·수치 조정·로그 추가처럼 구조가 바뀌지 않는 작은 수정은 예외로 바로 진행해도 된다.

---

## 2. MCP 에디터 조작 규칙 (Unreal MCP)
- **연결 정보:** `.mcp.json`의 `unreal-mcp` 서버 (`http://127.0.0.1:8000/mcp`, UE 5.9 내장 `ModelContextProtocol` 플러그인 + `AllToolsets`/`EditorToolset`). **언리얼 에디터가 실행 중일 때만 동작한다.** 연결에 실패하면 우회하지 말고, 에디터 실행 여부와 MCP 플러그인 활성화 여부를 확인해 달라고 사용자에게 요청한다.
  - 같은 포트(8000)를 쓰므로 **OnlyDungeon 에디터와 동시에 켜 두지 않는다.** 둘 다 켜져 있으면 먼저 켠 에디터에 연결된다.
  - Claude 데스크톱 앱(stdio 전용)에서 쓸 때는 `Tools/MCP/fr-mcp-bridge.mjs`를 거친다.
- **조작 범위:** 액터 배치, 블루프린트 생성·수정, 에셋 생성, 레벨 편집 등 에디터 조작은 MCP로 자유롭게 수행할 수 있다. **단, 실행 전에 반드시 승인을 받는다.**
- **승인 요청 형식:** 실행 전에 다음 내용을 제시하고 대기한다.
  1. 작업 목적 (한 줄)
  2. 대상 레벨 / 에셋 경로
  3. 생성·수정·삭제할 항목 목록
  4. 되돌릴 수 있는지 여부
- **승인 범위:** 한 번 승인된 계획 범위 안의 작업은 연속으로 수행해도 된다. 계획을 벗어나는 작업이 생기면 다시 승인을 받는다.
- **파괴적 작업 경고:** `Content/FreeRunner/` 밖의 에셋(GASP 샘플)은 Git으로 추적하지 않으므로(3장) **삭제·덮어쓰기·이름 변경은 Git으로 복구할 수 없다.** 이런 작업은 승인 요청 시 "복구 불가"를 명시한다.
- **에셋 경로:** 새 에셋은 `/Game/FreeRunner/` 아래에 만든다. 샘플 에셋(`/Game/Blueprints`, `/Game/Characters`, `/Game/Levels`, `/Game/Input`, `/Game/Widgets`, `/Game/IsolatedExamples` 등)은 직접 수정하지 않고, 필요하면 복제한 뒤 수정한다.
- **C++ 연동 순서:** 새 C++ 클래스를 부모로 하는 BP를 만들 때는 먼저 빌드 검증(10장)에 성공하고 에디터에 클래스가 반영된 것을 확인한 다음 MCP 작업을 시작한다.
- **작업 후 보고:** 실제로 변경된 에셋/액터 목록을 보고하고, 저장되지 않은 에셋이 있으면 알린다.

---

## 3. 버전 관리 규칙 (Source + 자체 에셋 LFS)
GASP 샘플 원본(약 5.5GB)은 Git에 올리지 않고, **소스 코드와 이 프로젝트에서 만든 에셋(`Content/FreeRunner/`)만** 추적한다. 에이전트는 다음 사항을 반드시 준수한다.

- **추적 대상:** `Source/`, `Config/`, `.uproject`, `.gitignore`, `.gitattributes`, `.clang-format`, `.mcp.json`, `.vsconfig`, `ValidateBuild.bat`, `CLAUDE.md`, `README.md`, `Docs/`(기획 문서), `Tools/`(빌드 스크립트, MCP 브리지 등 개발 도구), **`Content/FreeRunner/`(Git LFS)**
- **에셋 추적 범위:** `Content/` 중 `Content/FreeRunner/`만 추적하며, `.uasset`/`.umap`과 바이너리 원본은 `.gitattributes`에 따라 Git LFS로 저장된다. 그 밖의 `Content/` 폴더(GASP 샘플)는 절대 스테이징하지 않는다.
  - GitHub LFS 무료 한도는 저장 10GB·전송 월 10GB이고, 에셋을 고쳐 커밋할 때마다 파일 전체가 새로 저장된다. 큰 에셋(수십 MB 이상)을 처음 추가하거나 자주 다시 커밋할 때는 미리 사용자에게 알린다.
  - 외부에서 받은 원본(FBX, 텍스처 원본 등)은 `Import/`에 두며 Git으로 추적하지 않는다.
- **빌드/임시 폴더 추적 금지:** `Binaries/`, `Intermediate/`, `Saved/`, `DerivedDataCache/`, `.vs/`와 IDE가 생성하는 `*.sln`/`*.slnx`는 커밋하지 않는다.
- **`git add -A` / `git add .` 금지:** 변경한 파일만 경로를 지정해 스테이징하고, 커밋 전에 `git status`로 의도하지 않은 파일이 없는지 확인한다.
- **브랜치 구조 (feature → dev → main, PR 병합, 2026-12-02 결정):**
  - `main`: 안정판. **사용자 지시가 있을 때만** `dev` → `main` PR을 만들어 병합한다. `main`에 직접 커밋·푸시하지 않는다.
  - `dev`: 통합 브랜치. 직접 커밋하지 않고 feature 브랜치 PR로만 받는다. feature → `dev` 병합은 확인받지 않고 진행한다(사용자 위임).
  - feature 브랜치: `dev`에서 따고, 하나의 기능·수정만 담는다. 이름은 커밋 접두사에 맞춘다: `feat/`, `fix/`, `refactor/`, `chore/`, `docs/` + 짧은 영어 설명(예: `feat/wall-run-tuning`).
  - 작업 시작 전 `git branch --show-current`로 feature 브랜치인지 확인한다. `dev`·`main`이면 먼저 브랜치를 딴다(`git switch dev && git pull` → `git switch -c <이름>`).
- **PR 절차 (`gh` CLI):**
  1. feature 브랜치에서 원자적 커밋 → 빌드 검증(10장)·포맷(7장)·필요한 PIE 확인 → `git push -u origin <브랜치>`
  2. `gh pr create --base dev` — 본문: 요약 / 바뀐 코드·에셋 / 확인한 것 / 확인 못 한 것. PR 화면에서 에셋(LFS) 내용은 보이지 않으므로 바뀐 에셋 경로와 확인 결과(빌드, PIE, 캡처)를 꼭 적는다.
  3. `gh pr merge <번호> --merge` (병합 커밋 = 지금까지의 `--no-ff`와 같다) → `git fetch origin dev:dev`(feature 브랜치에 머문 채 로컬 dev를 병합 결과로 맞춤) → `git switch dev`(내용이 feature와 같아 파일이 바뀌지 않음) → `git branch -d <브랜치>` → `git push origin --delete <브랜치>`.
     **`--delete-branch`는 쓰지 않는다:** 병합 직후 로컬 브랜치를 옛 dev로 바꿔(fast-forward 전에 체크아웃) 에디터가 켜져 있으면 맵·에셋이 옛 버전으로 되돌아가고 새 에셋 파일이 지워진다. 에디터가 잠근 파일 때문에 fast-forward까지 실패해 디스크와 에디터 메모리가 어긋났다(2026-12-02, PR #3 — 에디터를 닫고 `git restore` + `git pull --ff-only`로 복구).
  4. `dev` → `main`도 같은 방식(`--base main`, 병합 커밋)이되 사용자 지시가 있을 때만. 브랜치는 지우지 않는다.
- **에디터와 브랜치 전환:** 브랜치를 바꾸면 `.umap`/`.uasset`과 C++가 바뀐다. 에디터가 켜진 채 내용이 다른 브랜치로 바꾸면 파일 잠금으로 전환이 실패하거나 에디터가 옛 에셋을 다시 저장할 수 있으므로, **내용이 달라지는 전환 전에는 저장 후 에디터 종료를 요청**하고 전환 뒤 빌드한다. `dev`에서 새 브랜치를 따거나, 병합 직후 `dev`로 돌아와 `pull`하는 경우는 파일이 바뀌지 않아 에디터를 켜 둬도 된다.
- **에셋 동시 작업 금지:** `.umap`/`.uasset`은 병합할 수 없다. 에셋을 고치는 브랜치는 한 번에 하나만 열어 둔다(맵은 `build_course01.py`로 다시 만들 수 있지만 수동 수정은 잃는다).
- **브랜치 보호:** 비공개 저장소 무료 요금제라 GitHub 브랜치 보호를 쓸 수 없다(API 403, 2026-12-02 확인). 대신 로컬 훅 `Tools/Git/hooks/pre-push`가 `main`·`dev`로의 직접 푸시를 막는다(`git config core.hooksPath Tools/Git/hooks`, 클론마다 한 번 설정). 사용자 지시로 꼭 직접 푸시해야 하면 `FR_ALLOW_PROTECTED_PUSH=1`을 붙인다.
- **원자적 커밋:** 한 번의 작업 단위에서는 하나의 기능이나 버그 수정만 커밋하고, 접두사로 종류를 반드시 명시한다. 커밋 메시지 본문은 한글로 작성해도 된다.
  - `Feat:` 새 기능 / `Fix:` 버그 수정 / `Refactor:` 동작 변화 없는 구조 개선 / `Chore:` 설정·빌드·도구 / `Docs:` 문서
  - 제목에 무엇을 했는지 구체적으로 쓴다. (예: `Feat: 벽 달리기 진입 판정 추가`)
- **푸시:** feature 브랜치 푸시와 `dev`로의 PR 생성·병합은 위 절차대로 진행한다. `main` 병합, 강제 푸시(`--force`), 히스토리 재작성은 사용자가 명시적으로 지시한 경우에만 수행한다.

---

## 4. 네이밍 규칙 (Unreal 표준 + `FR` 접두사)
Epic 코딩 표준의 타입 접두사를 따르고, **이 프로젝트에서 새로 작성하는 코드에는 타입 접두사 바로 뒤에 `FR`(FreeRunner)를 붙인다.**

| 종류 | 형식 | 예시 |
|---|---|---|
| Actor 파생 | `AFR...` | `AFRRunnerCharacter`, `AFRCheckpoint` |
| UObject/Component 파생 | `UFR...` | `UFRWallRunComponent`, `UFRTraversalComponent` |
| 구조체 | `FFR...` | `FFRLedgeHit` |
| 열거형 | `EFR...` (`enum class`, `uint8`) | `EFRParkourAction` |
| 인터페이스 | `UFR...` / `IFR...` | `UFRTraversable` / `IFRTraversable` |
| 델리게이트 | `FFR...Signature` | `FFROnCheckpointReachedSignature` |
| 로그 카테고리 | `LogFR...` | `LogFRMovement` |

- **파일명:** 클래스명에서 타입 접두사(A/U/F/E/I)만 뺀다. 예: `AFRRunnerCharacter` -> `FRRunnerCharacter.h/.cpp`
- **변수/함수:** PascalCase. bool은 `b` 접두사(`bIsWallRunning`). 멤버 변수에는 `FR`를 붙이지 않는다.
- **블루프린트/에셋:** 표준 에셋 접두사를 쓴다. `BP_`, `ABP_`(애님 BP), `WBP_`(위젯), `IA_`/`IMC_`(입력), `DA_`/`DT_`(데이터), `AM_`(몽타주), `A_`/`AS_`(애니메이션 시퀀스), `PSD_`(PoseSearch 데이터베이스), `CHT_`(Chooser 테이블), `M_`/`MI_`(머티리얼), `SM_`/`SK_`(메시), `NS_`(나이아가라), `L_`(레벨). 에셋 이름에는 `FR`를 붙이지 않고, `/Game/FreeRunner/` 폴더로 구분한다.
- **Gameplay Tag:** `FR` 없이 계층형으로 작성한다. 예: `Movement.Parkour.WallRun`, `State.Falling`, `Event.Checkpoint.Reached`.
- **C++ 폴더:** 새 코드는 `Source/FreeRunner/` 아래 기능별 폴더에 둔다. (현재 `Core/`) 새 최상위 폴더(예: `Character/`, `Movement/`, `Traversal/`, `Gameplay/`, `UI/`)를 처음 만드는 것은 구조 결정이므로 1장의 승인 대상이다.
- **include 경로:** 모듈 루트 기준 상대 경로를 쓴다. (예: `#include "Core/FRLogChannels.h"`) 새 폴더마다 `Build.cs`의 `PublicIncludePaths`에 경로를 추가하지 않는다.

---

## 5. Unreal Engine 5.9 표준 및 효율성 지향 코딩
UE 5.9의 최신 기능을 적극 활용하고, 실행 성능(CPU/메모리)을 고려한 Data-Oriented 방식을 지향한다.

- **최신 패러다임 우선:**
  - 헤더의 `UObject` 멤버 포인터는 반드시 `UPROPERTY()` + `TObjectPtr<T>`로 선언한다. `UPROPERTY`가 없으면 GC가 추적하지 않으므로 소유 참조는 항상 `UPROPERTY`를 붙인다.
  - **함수 인자, 반환값, 지역 변수는 원시 포인터(`T*`)를 쓴다.** (Epic 표준)
  - 레거시 시스템보다 최신 엔진 기능을 우선한다. 예: `Enhanced Input`, `Chaos Physics`, 모션 매칭(`PoseSearch`), `Chooser`, `MotionWarping`
  - 거대한 상속 트리 대신 **`ActorComponent` + 인터페이스 조합**을 기본으로 한다. `GameFeatures`(Modular Gameplay Features) 플러그인 도입은 1장의 승인 대상이다.
- **성능 중심 효율성:**
  - **캐시 지역성:** 대량으로 반복 처리하는 데이터는 개별 `UObject` 할당보다 구조체 배열(`TArray<FStruct>`)을 우선 검토한다.
  - **컨테이너:** 크기를 예측할 수 있으면 `Reserve()`를 호출한다. 생성자 인자로 요소를 직접 만들 때는 `Emplace()`, 이미 만든 객체를 넣을 때는 `Add(MoveTemp(Value))`를 쓴다.
  - **Tick 최소화:** 새로 만드는 Actor/Component는 `PrimaryActorTick.bCanEverTick = false;` / `PrimaryComponentTick.bCanEverTick = false;`를 기본값으로 둔다. 매 프레임 갱신이 필요하면 먼저 `FTimerManager`, 델리게이트, 이동 컴포넌트 콜백으로 대체할 수 없는지 검토한다. (`CharacterMovementComponent`, `AnimInstance`처럼 엔진이 원래 Tick하는 클래스와, 매 프레임 판정이 본질인 벽 달리기 등 이동 상태는 예외)
  - **에셋 로딩:** 무거운 에셋 참조는 `TSoftObjectPtr`/`TSoftClassPtr`로 선언하고 필요할 때 비동기 로드한다.
- **메모리 및 GC 안전성:**
  - 소유하지 않는 약한 참조는 `TWeakObjectPtr<T>`를 쓴다.
  - `UObject` 포인터는 역참조 전에 단순 `nullptr` 비교 대신 **`IsValid(Obj)`**로 검증한다. (PendingKill/Garbage 상태 포함)
  - `TWeakObjectPtr`는 `.IsValid()` 또는 `.Get()` 결과로 검증하고, UObject가 아닌 포인터(`TSharedPtr`, 일반 C++ 포인터)는 `nullptr`/`IsValid()` 멤버 함수로 검증한다.
- **C++ / 블루프린트 경계 (기본값, 예외는 1장 승인 대상):**
  - 새 게임 로직, 판정(트레이스·가장자리 탐색), 데이터 구조, 계산은 C++에 둔다. 블루프린트는 에셋 조립, 수치 튜닝, 연출과 GASP 기존 BP 로직과의 연결에 쓴다.
  - 노출은 최소 권한으로 한다. 기본은 `EditDefaultsOnly` / `BlueprintReadOnly`이고, 쓰기 권한(`BlueprintReadWrite`, `EditAnywhere`)은 이유가 있을 때만 준다.

---

## 6. GASP(Game Animation Sample) 기반 확장 규칙
- **먼저 읽고 고친다:** GASP 캐릭터 BP, 애님 BP, Chooser 테이블, PoseSearch 데이터베이스를 수정·확장하기 전에 MCP로 해당 에셋 구조(변수, 함수, 그래프, 테이블 행)를 먼저 확인하고, 추측으로 노드나 변수 이름을 가정하지 않는다.
- **샘플 원본 보존:** 샘플 BP·애님 BP·Chooser·데이터베이스는 직접 고치지 않고 `/Game/FreeRunner/` 아래로 복제해 쓴다. 복제본이 샘플 원본을 참조하는 구조는 그대로 두어도 된다.
- **새 동작 추가 흐름:** 애니메이션 시퀀스 추가 -> 전용 PoseSearch 데이터베이스(또는 기존 DB 복제본)에 등록 -> Chooser 행 추가 -> 진입 조건(판정 코드) 연결 순서로 진행하고, 각 단계 결과를 보고한다.
- **Traversal 판정:** 샘플의 Traversal은 `LevelBlock_Traversable`(가장자리 스플라인 자동 생성)에서만 동작한다. 옥상 오브젝트는 이 블록을 쓰기로 결정했다(2026-11-26). 트레이스 기반 판정으로 바꾸는 것은 1장의 승인 대상이다.
  - **세로로 긴 블록에서는 동작하지 않는다.** 건물은 본체 `LevelBlock` + 상단 200cm `LevelBlock_Traversable` 캡으로 나눠 만든다. (`L_FR_Rooftops` 참고)
  - **난간 박차기 점프 (2026-12-01, 사용자 승인 설계):** 옥상 끝 난간처럼 뒤에 바닥이 없는 얇은 벽에서는 샘플이 Vault를 골라 틈으로 떨어진다. Vault 도중 점프 키를 다시 누르면 몽타주를 끊고 난간 위에서 앞으로 뛴다. 샘플 BP는 몽타주 중 점프 입력을 막으므로(`CanPerformJumpAction` = DefaultSlot 비활성), `AFRRunnerCharacter::SetupPlayerInputComponent`가 `ParapetJumpAction`(= `IA_Jump`, `BP_FRRunner` 기본값)을 C++에 따로 묶는다. 조건: 이동 모드 Flying + 우리 벽 동작 몽타주가 아닌 샘플 몽타주 + 진행률 `ParapetJumpWindowStart~End`(0.42~0.60) + 발 앞 200cm 지점 아래 300cm 안에 바닥 없음(허들·맨틀 제외). Traversal 시작 0.1초 안의 입력은 그 Traversal을 시작시킨 입력이라 무시하고, 구간 전에 누르면 0.25초까지 기억했다가 구간이 열릴 때 뛴다. 몽타주를 블렌드 없이 끊고(남은 루트 모션이 속도를 덮지 않게), 샘플이 충돌·이동 모드를 되돌린 **다음 틱에** `UFRCharacterMovementComponent::LaunchParapetJump`(Falling, 앞 = Traversal 직전 지면 속도 600~840, 위 500)로 뛴다(Walking으로 바뀌면 위쪽 속도가 지워지므로). 한 Traversal에 한 번, 리스폰·랙돌·종료 때 취소. 측정(할렘 `H_c1r0N_3` 90cm 난간 → 7m 옆길 → `H_c1r1S_2`): Vault 몽타주는 진행률 0.29 시작, 0.42~0.5에서 가장 높음(지붕 +0.86m), 0.61쯤 끝. 질주 840은 일찍·중간·늦게 누른 경우 모두 건너편 지붕(또는 건너편 난간 위)에 착지, 달리기 600은 꼭대기에서 떠도 약 0.3m 모자람(7m 옆길은 질주 전제), 안 누르면 기존대로 Vault 후 낙하, 허들 중 누르면 반응 없음.
  - **늘린 블록의 옆 이동 버그 → `BP_FRLevelBlockTraversable` (2026-12-01):** 샘플 `GetLedgeTransforms`는 짚을 가장자리 지점을 "끝에서 MinLedgeWidth/2"로 제한하는데, 스케일한 블록에서는 스플라인 거리 함수와 길이의 단위가 달라 지점이 가장자리의 30~70% 범위로 몰렸고, Motion Warping이 캐릭터를 옆으로 2.5~4.2m 끌어당겼다(허들·맨틀·Vault·벽 오르기 끝 Catch 모두). 샘플의 자식 BP `/Game/FreeRunner/Blueprints/World/BP_FRLevelBlockTraversable`이 이 함수를 재정의해 월드 좌표(cm)로 계산한다: 가장자리(점 2개짜리 직선)의 시작·끝 점에 부딪힌 지점을 투영하고 끝에서 30cm 안쪽으로 제한, 최소 폭 판정도 cm 길이로 한다. 자식이라 `AC_TraversalLogic`의 형 변환과 벽 오르기의 클래스 검사가 그대로 통과한다. 건물·오브젝트 키트는 이 BP를 기본으로 쓴다. 측정: 허들·맨틀·난간 벽 오르기 모두 옆 이동 0. **새로 직접 배치하는 Traversable 블록도 샘플 대신 이 BP를 쓴다**(`L_FR_Rooftops` 체육관에 직접 놓은 샘플 블록은 아직 원본).
  - 측정값(CMC, 달리기 500/질주 650~700): 얇은 벽 75~125cm 허들, 150cm 이상 통과 불가 / 블록 100~150cm 맨틀, 200cm 높은 벽 오르기, 250cm 이상 불가 / 깊이 59cm 미만 허들, 59cm 이상 맨틀 / **Vault는 장애물 뒤에 바닥이 없을 때만**(옥상 끝 난간 등) 선택된다 (`CHT_TraversalMontages_CMC`: 앞·뒤 가장자리 있음 + `HasBackFloor` 거짓 + 깊이 59cm 미만) / 평지 갭: 달리기 5m, 질주 7m
  - **파이프·빔(`BP_FRPipe`)**: 길이 방향 끝으로 다가가면 폭 20cm까지 맨틀로 올라타고 위를 걸어 건넌다(허공 위 14m 확인). 옆에서 다가가면 허들. 바닥에 놓인 45cm 이하 파이프는 맨틀 없이 계단처럼 올라선다. 액터 스케일 X=길이, Y=폭, Z=높이(cm/100), 기준점은 모서리.
  - **벽 동작 진입 (`UFRCharacterMovementComponent::TryStartWallAction`, 2026-11-28 결정):** 공중에서는 벽에 닿으면 자동(캡슐이 부딪힌 벽은 `HandleImpact`로 기억, 아니면 입력 방향·진행 방향 좌우 트레이스로 30cm 이내), 땅에서는 벽 앞 60cm 이내에서 점프 키. 이동 입력이 있어야 하고 입력이 벽 반대쪽이면 안 함, 낙하 속도 1000 이하, `NoWallRun` 태그 제외, **직전에 쓴 벽만 제외**(오르기·벽 달리기 공통, 다른 벽을 거치면 다시 붙음, 착지하면 초기화 — 2026-11-28 변경). 같은 벽은 액터뿐 아니라 **같은 면**(법선 내적 0.98 이상, 면 거리 30cm 이내)으로도 판정한다: 건물 본체·캡·난간은 서로 다른 액터라, 액터만 비교하면 오르기 실패 후 위아래 액터에 계속 다시 붙어 오르기를 반복했다. **카메라(컨트롤 회전 Yaw)와 벽 정면 사이 각도**로 분기: 0~35도 벽 타고 오르기, 35~110도 카메라가 향한 쪽으로 벽 달리기(머리·발 높이가 모두 벽이 아니면 오르기), 110도 넘으면(벽을 등짐) 아무것도 안 함. 진입 속도 조건 없음. 벽 달리기는 발밑 50cm 안에 바닥이 있으면 미루므로, 땅에서 점프 키를 누르면 일반 점프 후 50cm 떠서 붙는다(낮게 붙으면 건너편 옥상에 못 닿음). 측정(WALL GYM 350 벽, 진입 방향 정면): 카메라 0·30도 오르기→올라섬, 45·70·90·-90도 벽 달리기(방향이 카메라를 따름), 120도 일반 점프, 땅·정지·저속 시작 모두 오르기 성공.
  - **벽 타고 오르기 (`UFRCharacterMovementComponent` WallRunUp)**: 시작 위치에서 최대 250cm(`MaxClimbHeight`) 타고 오르며 매 프레임 손 높이(발+150cm, `LedgeReachOffset`)에서 벽이 끝났는지 보고, 끝난 곳의 윗면이 `LevelBlock_Traversable`이면 `BP_FRRunner`의 `RequestSampleTraversal` 이벤트로 샘플 잡기(`Catch_Cliff`)에 넘긴다. 윗면이 없거나 다른 종류거나 250cm를 다 오르면 벽에서 밀려나 떨어진다. 윗면 탐색은 지금 벽면까지의 거리 + 10cm 안쪽에서 내려찍는다(지붕 끝 20cm 두께 난간도 잡도록, 2026-11-28). 손이 닿았는데 샘플 Traversal이 올라서기를 시작하지 못하면(얇은 난간 + 뒤에 낮은 지붕 등, 0.05초 뒤 Flying·샘플 몽타주 여부로 확인) `TryLedgeMountFallback`으로 가장자리 위 30cm까지 띄우고 지붕 쪽으로 300cm/s 밀어 넘긴다(박차기 몽타주 재생). 측정: 낮은 지붕(2100)→난간 있는 건물(2400, 난간 2480) 박차기 유무 모두 올라섬, WALL GYM은 기존대로 샘플 Catch. **오르는 중 점프 키 = 박차기**(오르기 한 번에 1회, `TryWallClimbBoost`): 현재 위치에서 상승 속도를 `ClimbBoostSpeed`(650)로 다시 올리고 오를 수 있는 높이를 `ClimbBoostHeight`(150)만큼 늘린다(최대 400cm, 손 약 5.5m). 겉모습은 `AM_WallClimbBoost`(`BP_FRRunner.WallClimbBoostMontage`, 속도 1.0): Mixamo `Sprint To Wall Climb` 리타깃(`A_RT_SprintToWallClimb`)의 10~20프레임(두 손으로 벽 위를 짚으며 다리로 벽을 차는 구간)을 `A_WallClimbBoost`에 다시 구웠다. 루트 고정·골반 (첫 프레임 수평 위치, 높이 95) 고정으로 제자리화, `spine_01` -12도·`spine_03` -8도로 상체를 벽 쪽 5~14도 숙임(더 숙이면 손이 머리 아래로 내려감), 두 손은 구간 중간에 머리보다 3~13cm 위. 한 팔만 머리 위로 굳혀 꽂은 이전 버전(샘플 제자리 점프 기반)은 어색해서 바꿨다(2026-11-30). 비어 있으면 오르기 몽타주를 다시 재생하고, 떨어지면 두 몽타주를 모두 끈다. 측정: 500cm 벽 박차기 없이 실패·박차기로 성공, 900cm는 박차기로도 실패. 샘플 점프 입력이 몽타주에 막히지 않도록 `CanPerformJumpAction`에 `IsWallRunningUp`도 OR로 넣었다. 측정(달리기 600): 땅에서 300~400cm 성공, 450·500·900cm 떨어짐. 측정용 `WALL GYM`(키 9): 1열 x7200(250/300/350/400), 2열 x8400(450/500/900 가장자리 없음, 1열 벽 사이 틈으로 지나감).
  - **외부 애니메이션(Mixamo) 리타깃 절차 (2026-11-27 확립):** 원본 FBX는 `Import/Mixamo/` → Interchange로 `/Game/FreeRunner/Animations/Mixamo/Source/`에 가져온다(Y Bot 스켈레톤, 머티리얼 제외) → `IK_YBot`(자동 생성 21체인) + `RTG_YBot_To_Mannequin`(대상은 샘플 `IK_UEFN_Mannequin`, Root Motion 오퍼: 대상 루트 `root`, 골반에서 생성, 높이 오프셋 Z -108) → `/Game/FreeRunner/Animations/Retargeted/A_RT_*` → **IK 본(`ik_foot_*`, `ik_hand_*`)을 FK에서 굽는다**(리타깃 직후에는 기준 자세로 굳어 있음). 구간을 잘라 쓸 때 `resize_number_of_frames`는 앞쪽을 자르지 못하므로 키를 다시 써서 만든다.
  - **벽 차고 오르기 겉모습:** `AM_WallRunUp`(`A_WallRunUp_Kick`, Mixamo Wall Run의 0.2~0.93초, 루트 모션 켜짐·기준 자세 잠금)을 `BP_FRRunner.WallRunUpMontage`로 재생. 원본은 상체가 벽 반대로 8~20도 젖혀져 "벽을 걷는" 느낌이라, `spine_01` -25도·`spine_03` -18도(메시 X축)를 더해 상체가 벽 쪽으로 14~29도 숙도록 키를 다시 구웠다(2026-11-28). 재생 속도는 250cm를 끝까지 오르는 시간에 맞춰 자동으로 정한다(`bMatchMontageToClimbTime`, 약 1.2). 이동은 C++이 맡고, 가장자리 도달 시 샘플 Catch 몽타주가 덮어쓴다.
  - **벽 달리기 (`UFRCharacterMovementComponent` WallRun):** 진입은 위 벽 동작 판정. 붙으면 위로 250 → 벽 중력 500으로 1초 동안 진입 속도(최소 500, 최대 840 = 질주 속도) 유지(달리기 약 5.8m, 질주 약 8m, 끝 높이 ≈ 시작 높이). 점프 = 벽 차고 점프(벽 반대 400 + 위 500 = 기본 점프와 같은 높이, 수평 속도 합은 `WallJumpMaxHorizontalSpeed` 840 이하로 벽을 따라가는 속도를 줄임, 맞은편 벽에 다시 붙음). 연속 벽 점프로 속도가 쌓여 기본 점프(질주 약 8.6m)보다 멀리 뛰던 문제를 막으려고 2026-11-28에 상한을 걸었다. 벽이 끝남·꺾임(30도)·앞 막힘·천장·입력을 벽 반대로 꺾음·시간 초과로 끝난다. 샘플 점프 입력은 몽타주 재생 중 막히므로 `BP_FRRunner.CanPerformJumpAction`에 `IsWallRunning`을 OR로 추가했다. 측정용 `WALL RUN GYM`(키 0, y -14200~-11000): L1 5.5m 갭+오른쪽 벽 10m, L2 마주 보는 벽 연속(오른쪽→왼쪽), L3 바닥 위 15m 벽, L4 갭 위 3m 벽(떨어짐 확인), **L5 마주 보는 벽 사이 건너기**(간격 350cm, 15m 갭 x6000~7500, 벽 x5800~7700 높이 34m, 착지 패드 x7500~8700): 벽 달리기 0.5초마다 벽 차고 점프로 왼쪽→오른쪽→왼쪽 후 착지, 벽 달리기 한 번만으로는 갭에 떨어짐. 벽 차고 점프 한 번에 약 +1.6m씩 높아진다(위쪽 500).
  - **벽 달리기 겉모습:** 샘플 질주 루프 `M_Neutral_Sprint_Loop_F`(1배속 700cm/s)를 `/Game/FreeRunner/Animations/WallRun/A_WallRunSprint_L`로 복제해 루트 고정(제자리), 골반을 메시 Y축(앞) 기준 -30도 기울여 몸을 벽 반대쪽으로 눕히고 X +27 옮겨 디딤 발이 벽면(약 30cm)에 닿게 한 뒤 IK 본을 굽고, `MirrorModifier` + 샘플 `MDT_UEFN_Mannequin`으로 `A_WallRunSprint_R`을 만들었다 → `AM_WallRunSprint_L/R`. `BP_FRRunner`: `bLoopWallRunMontage`(C++에서 첫 구간을 `Montage_SetNextSection`으로 반복), 재생 속도 = 벽 달리기 속도 / `WallRunAnimReferenceSpeed`(700), 범위 0.7~1.5. 측정: 재생 속도 달리기 0.83·질주 1.16·왼쪽 벽 0.92(평소 질주 걸음 속도), 디딤 발 slip 중앙값 0.17~0.37. 이전 Mixamo 기반 `A_WallRunLoop_*`(2.6~3배속이라 발이 너무 빨랐음)·`A_WallRun_*`과 그 몽타주는 쓰지 않는다. Python API로는 몽타주 구간 연결을 바꿀 수 없어서 반복은 C++에서 건다.
  - **BP 기본값을 Python으로 바꿀 때 주의:** `get_default_object()`로 BP 클래스 기본값(CDO)을 바꾼 뒤에는 반드시 BP를 컴파일하고 저장한다. 컴파일하지 않으면 스폰되는 액터에 새 값이 복사되지 않는다(2026-11-28 확인).
  - **레벨 저장 주의:** MCP로 레벨 액터를 옮긴 뒤 `save_dirty_packages`만으로는 맵이 저장되지 않은 적이 있다(2026-11-28). `LevelEditorSubsystem.save_current_level()`로 저장하고 맵을 다시 열어 확인한다.
  - **PIE 캡처 주의:** `SceneCaptureToolset.Capture`를 PIE 도중에 부르면 게임이 잠깐 멈춰 다음 프레임 시간이 길어지고, 벽 오르기 같은 이동 판정 결과가 달라질 수 있다(2026-11-28 확인). 판정 테스트와 캡처는 따로 돌린다.
  - **Mixamo 다운로드 주의:** 데스크톱 앱 브라우저는 `Import/Mixamo/`에 원래 파일 이름으로 저장하므로, 같은 이름(예: `Wall Run.fbx`)이면 기존 파일을 덮어쓴다. 받은 직후 이름을 바꾼다.
  - **공중 조향 (`UFRCharacterMovementComponent`, 2026-12-01):** `MOVE_Falling`에서 엔진 AirControl(샘플 0.25 × 최대 가속 500 = 거의 안 휨) 대신 `CalcVelocity`가 `ApplyAirSteering`을 쓴다. 원래 입력은 `PhysFalling` 시작에서 `AirInputAcceleration`으로 기억(엔진이 CalcVelocity 동안 Acceleration을 줄여 둠). 수평 방향을 `AirSteerRate`(180도/초 × 입력 크기)로 틀되 공중에 뜬 순간의 방향(`AirLaunchDirection`, `OnMovementModeChanged`에서 기억, 발사형 점프는 `SuppressAirSteering`에서 다시 잡음, 50 아래로 멈추면 비우고 다시 움직이는 방향으로 새로 잡음)에서 `AirMaxTurnAngle`(30도)까지만, 빠르기 유지. `AirAccelSpeedLimit`(400) 아래면 `AirAccel`(1000) 가속, 입력이 뒤쪽(`AirBrakeInputDot` -0.5 이하)이면 `AirBrakeDecel`(1500) 감속. 몸 회전은 `GetDeltaRotation` 재정의로 공중에서 `AirRotationRate`(720, 샘플 BP `UpdateRotation_PreCMC`가 매 틱 넣는 200을 덮음). 조정 이력(같은 날): 180/각도 제한 없음 → "더 자유롭게"로 360·가속 600까지 → "좌우로 너무 멀리"로 180·30도 제한·가속 400까지. 난간 박차기·보조 올라서기 직후 0.25초(`AirSteerDelayAfterLaunch`)는 조향 멈춤, 벽 차고 점프는 착지·다음 벽 동작까지 조향 금지(`bAirSteerBlockedUntilLanded`; 앞 입력을 유지하면 마주 보는 벽 3.5m에 못 닿는 계산). PIE 측정(평지 발판, 지금 값): 질주 점프 앞 입력 8.7m, 질주 점프 + 옆 입력 앞 7.7m·옆 3.7m(제한 전 약 7m), 질주 점프 + 뒤 입력 2.2m, 제자리 점프 + 앞 3.3m, 제자리 점프 + 옆 3.3m. 벽 달리기 L5 연속 벽 점프는 다시 재지 않았다. 테스트에서 `set_control_rotation`은 카메라 시스템이 바로 되돌리므로 회전은 `IA_Look` 입력으로 주고, 조정값은 `EditDefaultsOnly`라 PIE 인스턴스에서 바꿀 수 없다.
  - **속도감 연출 (2026-12-01):** `UFRMovementFeedbackComponent`(`Character/`, 캐릭터 생성자에서 `MovementFeedback`으로 붙음, Tick 없음)가 설정·상태를, `UFRCameraModifier`(`AFRPlayerController::BeginPlay`가 카메라 매니저에 추가)가 샘플 Gameplay Camera 리그 결과 위에 덧입힌다. 수정자가 카메라 갱신마다 `UpdateFeedback(FApp::GetDeltaTime())`을 불러 매 프레임 계산은 한 곳(실제 시간 기준)에서만 한다. 질주 시야각(600 → 840에서 +8도), 벽 달리기 롤(벽 반대로 6도), 착지 흔들림(`LandedDelegate`, 낙하 900 이상, 1800에서 최대: 25cm·4도, 0.35초), 속도선(`M_FR_SpeedLines`: PostProcess·AfterTonemapping, Custom 노드로 화면 가장자리 방사선, `Intensity` 파라미터, 720 → 840 또는 낙하 1200 이상), 바람 소리(샘플 `Starter_Wind05`를 `FRWindAudio`로 반복 재생 — 샘플 에셋은 반복이 없어 `OnAudioFinished`에서 다시 틂, 속력 300 → 1600에서 볼륨 0 → 0.8). 낙하 연출(랙돌·슬로우) 중에는 끄고, `ResetForRespawn`이 즉시 초기화. 조정값과 머티리얼·소리는 `BP_FRRunner`의 `MovementFeedback` 컴포넌트 기본값. PIE 확인: 시야각 80 → 88 → 80, 18m 낙하 착지 피치 -2.3도 출렁임, 바람 볼륨 속도 따라 상승, 질주 속도선(`CaptureGameViewport`로 확인 — 오프스크린 `Capture`는 카메라 수정자 후처리를 안 그린다). 벽 달리기 롤은 아직 재지 않았다. **새 머티리얼을 Python으로 만든 뒤 `save_loaded_asset`만 하고 에디터를 끄면 저장 안 된 적이 있다 → `EditorAssetLibrary.save_asset(path, False)`로 저장하고 파일을 확인한다.**
  - **슬라이딩:** 이동 모드는 Walking 유지 + `UFRCharacterMovementComponent::bIsSliding`(`CalcVelocity`/`GetMaxSpeed` 재정의, 샘플 Mover 슬라이딩 수치). 웅크리기 키(토글)에서 `AFRRunnerCharacter::Crouch`가 시작, 느려지면 자동으로 일어섬(머리 위가 막히면 웅크림 유지), 슬라이딩 중 점프는 속도 유지. 애니는 `ABP_FRRunner`(CMC ABP 복제)가 `CHT_FR_PoseSearchDatabases`(복제, MovementMode 열 추가: Sliding이면 `PSD_Relaxed_Slide_FeetOut/KneesOut`)를 쓰고, `BP_FRRunner.Get_PropertiesForAnimation`이 `IsSliding`일 때 `MovementMode = Sliding`을 넘긴다. 측정용 `SLIDE GYM`(덕트 130/150, 20도 경사).
  - **캐릭터 외형 Casual 01 (2026-12-03, 사용자 확정):** Fab 팩 **Stylized Character Kit: Casual 01**(`Content/SCK_Casual01/`, Git 밖 — 다른 PC는 Fab에서 설치, 설치 전에 에디터 Fab 탭에서 Epic 콘텐츠 라이선스 동의가 필요하다)의 완성형 `MESH_PC_02`(후드 재킷). UE4 마네킹 스켈레톤이라 샘플 `BP_UE4_Mannequin`을 복제한 `/Game/FreeRunner/Blueprints/Character/BP_FRVisual_Casual01`(`ABP_GenericRetarget` → `RTG_UEFN_to_UE4_Mannequin`)에서 메시만 바꿨고, `BP_FRRunner.VisualOverride` 클래스가 이 BP다. 숨긴 마네킹 대비 발 4·손 10·머리 13cm(UE4 체형 차이, 캡처상 어색하지 않음). 완성형은 `PC_00` 속옷 기본 몸 / `PC_01` 티셔츠 / `PC_02` 재킷 / `PC_03` 반팔이고 부위 메시(`Models/MESH_*`)로 조립도 된다. 처음 PIE는 셰이더 컴파일로 잠깐 회색 격자로 보인다. 아래 Kellan 항목의 구조(VisualOverride + 마네킹 숨김 + 관리 컴포넌트 삭제)를 그대로 쓴다.
  - **캐릭터 외형 Kellan (2026-12-03, 시험 적용 → Casual 01로 교체):** `BP_FRRunner`의 샘플 `VisualOverride`(`CharacterMesh0`에 붙은 ChildActorComponent) 클래스를 샘플 `/Game/MetaHumans/Kellan/BP_Kellan`으로 두고, `CharacterMesh0`(마네킹, `ABP_FRRunner`)은 숨김(`visible` 끔, 애님은 `AlwaysTickPoseAndRefreshBones`라 계속 돈다). Kellan의 `Body`는 샘플 `ABP_GenericRetarget`으로 부모 메시 자세를 복사하고 옷·신발이 따라간다. 샘플 `BP_VisualOverrideManager` 컴포넌트는 지웠다 — `GM_Sandbox`·CVar 기준으로 동작해 `GM_FR`에서는 실패하고 OnRep으로 덮어쓴 클래스를 null로 되돌렸다. 이동·판정·충돌은 숨긴 마네킹 그대로라 외형만 바뀐다. PIE 측정(`L_FR_Course01`): 발·골반 0~1cm, 손 1cm, 머리 5cm(체형 차이) — 발 미끄러짐은 마네킹과 같다. 점프·낙하 랙돌·리스폰 모두 따라감. 리스폰 직후 1프레임쯤 랙돌 자세가 남아 보이는 것은 기존과 같다. Kellan(MetaHuman, 그룸 포함)은 샘플 에셋이라 Git 밖이다.
  - **Chooser 복제 시 주의:** Chooser의 컨텍스트 파라미터(Class)를 복제 ABP 클래스로 바꾸면 ABP의 Evaluate Chooser 노드 입력 핀 이름이 바뀌어 연결이 끊긴다. 노드의 새 핀에 self를 다시 연결한다. **`ABP_FRRunner`는 FR 복제 Chooser만 쓴다 (2026-12-03):** 샘플 Chooser(컨텍스트 `SandboxCharacter_CMC_ABP_C`)를 그대로 부르면 PIE 내내 `LogChooser: Error: ... expects an object of type SandboxCharacter_CMC_ABP_C, but ... ABP_FRRunner_C` 오류가 쌓였다(복제 ABP는 자식 클래스가 아니라 형이 다름). 중첩 Chooser는 루트의 컨텍스트를 쓰지만, 행 결과로 **다른 에셋** Chooser를 가리키면 그 에셋의 컨텍스트가 따로 검사된다. 그래서 모션 매칭 `CHT_FR_PoseSearchDatabases`의 행·기본값이 가리키던 샘플 `CHT_PoseSearchDatabases_Dense/Sparse/ExtremeSparse`를 `MotionMatching/CHT_FR_PoseSearchDatabases_*`로, 상태 머신 `SetBlendStackAnimFromChooser`의 Evaluate Chooser가 쓰던 `CHT_CMCCharacterAnimations`를 `StateMachine/CHT_FR_CMCCharacterAnimations`로 복제하고 컨텍스트 0(Class)을 `ABP_FRRunner_C`로 바꿨다(컨텍스트 1 `S_ChooserOutputs` 구조체는 그대로). 바인딩(속성·함수 이름)은 복제 ABP에 모두 있음을 확인했다. 새 Chooser를 쓰게 되면 같은 방식으로 복제한다. 상태 머신 경로(`UseExperimentalStateMachine`)는 인스턴스에서 바꿀 수 없어 따로 켜서 재보지는 않았지만, 모션 매칭에서도 Idle Break 등에서 평가되어 고치기 전 오류에 `Stand Idles`가 나왔고 고친 뒤 0건이다.
  - **BP 그래프 수정 시 주의:** `BlueprintDslToolset.Write`로 기존 그래프에 항목을 추가하면 다른 항목의 코멘트 박스가 사라진다(2026-11-27 확인). 기존 그래프에는 `BlueprintToolset`의 노드 단위 도구(AddEvent/CreateNode/ConnectPins)를 쓰고, 샘플 BP 복제본의 노드는 `declaringClass`를 복제본 클래스로 지정한다.
  - 테스트에서 Traversal 몽타주 도중 캐릭터를 순간이동시키면 이동 모드가 Flying으로 남는다. 테스트 스크립트에서는 몽타주를 멈추고 이동 모드를 초기화한 뒤 옮긴다.
- **건물 키트 `AFRBuilding` (`World/`, 2026-12-01):** 크기(`Footprint`, 100 단위)·지붕 높이(`RoofHeight`)·면별 난간(`ParapetPosX/NegX/PosY/NegY`)·옥상 역할·리스폰 위치 비율/방향을 정하면 `OnConstruction`에서 자식 액터로 본체 `LevelBlock` + 200cm 캡 `BP_FRLevelBlockTraversable` + 난간 + `AFRRooftopZone`을 조립한다. 액터 위치 = 건물 모서리(최소 X·Y)의 거리 바닥. 자식 액터에서도 샘플 Traversal(Vault 확인)·벽 오르기·옥상 영역 등록·리스폰이 개별 배치와 똑같이 동작한다. 자식 액터는 템플릿에서 다시 만들어지므로 옥상 영역 설정은 `GetChildActorTemplate()`과 현재 자식 둘 다에 적용해야 유지된다. 그래도 PIE에서는 자식이 기본값(역할 Normal)으로 다시 만들어지므로 `BeginPlay`에서 한 번 더 적용한다(2026-12-01, 이게 없으면 출발 영역이 없어 주행 시계가 시작되지 않았다). 시험 건물: `L_FR_Rooftops`의 `KitTest_B1_Low`/`KitTest_B2_High`(x 12000~15500, y -13000). **외벽 장식 (2026-12-02, 아트 사실감 2단계, 설계 승인):** `AFRBuilding`이 충돌 없는 큐브 인스턴스 ISM 3개(`TrimCornice` / `TrimBand`(띠·인방) / `TrimSill`(그림자 없음))를 `OnConstruction`의 `BuildFacadeTrim()`에서 다시 만든다(인스턴스는 레벨에 저장). 스타일은 `UFRFacadeTrimSet`(`World/FRFacadeTrimSet.h`) = `/Game/FreeRunner/Data/DA_FacadeTrim`, 컨셉별 `FFRFacadeTrimStyle`(코니스 높이·크라운·튀어나옴·재질, 1층 위 띠, N층마다 띠, 창턱, 인방, cm). 내용은 스크립트 `TRIM_STYLES` → `build_facade_trim_set()`: 브라운스톤 어두운 금속 코니스 + 석재 창턱·인방, 아파트 석재 코니스 + 3층마다 띠 + 창턱, 사무 얇은 갓돌, 타워 화강암 + 6층마다 띠, 공장 콘크리트, 공사장 없음. 코니스는 면의 벽 맨 위(난간이 있으면 난간 위 — 지붕선에 두니 그 위로 맨 난간 벽이 띠처럼 남았다)를 덮고, X 면은 양끝을 튀어나온 만큼 늘려 모서리를 막는다. 띠·창턱·인방은 그 건물 `SurfaceMaterial`의 창 격자(`FloorHeight`·`WindowSpacing`·`WindowWidth`·`WindowHeight`·`SillHeight`·`GroundFloorZ`·`TopMargin`)를 읽어 재질과 같은 월드 격자로 놓고, 창 전체가 재질 유효 범위에 드는 층만 쓴다. 회전한 건물은 창턱·인방을 건너뛴다. 면별 켜기는 `TrimFaces`(네 면): `apply_facade_trim()`이 60cm 안에 붙은 이웃이 면 길이의 90% 이상을 덮고 높이가 같거나 높으면, 또는 3구역처럼 더 높은 건물과 겹치며 같은 면을 공유하면 끈다(264채 1056면 중 298면). 속성을 바꿔야 다시 조립되므로 한 번 모두 끈 값을 넣었다가 원하는 값을 넣는다. 결과: 코니스 1488, 띠·인방 9940, 창턱 12549 인스턴스. **튀어나옴은 몇 cm로 제한한다**(2026-12-02: 30~40cm 코니스에 벽 오르기·벽 달리기 때 손발이 겹쳐 보임 → 코니스 6~14cm, 띠 3, 창턱 4, 인방 2; 측정 최대 14cm). 코니스는 높이·색으로 읽힌다. 성능: 같은 세션에서 장식을 숨겼을 때와 차이 없음(13.6 vs 13.2ms; 이 세션은 재시작 뒤 카메라가 밝은 고층 쪽을 향해 시작해 앞선 9.7ms와 직접 비교할 수 없다).
- **옥상 오브젝트 키트 `AFRRooftopProp` (`World/`, 2026-12-01):** `PropType`(동작 13종 + 꾸밈 7종 + 경사로 + Custom)을 고르면 기획서 3-3 치수대로 조각(자식 액터)을 조립한다. 꾸밈 7종(화분·화분대·천창·해치·배기 파이프·빨랫줄 기둥·배기팬, 2026-12-01)은 벽 동작을 막고, 화분대만 허들(Traversable), 천창(40cm)은 밟고 지나간다. 새 종류는 열거형 끝에 붙인다(저장된 레벨 값 유지). **경사로(`Ramp`, 2026-12-01):** `SizeOverride` X = 수평 거리, Y = 폭, Z = 오르는 높이, +X 방향으로 오른다. 판자 1장 + 계단식 받침 3단(판자 밑이 비어 있으면 옆으로 들어가 높은 쪽 끝에 갇힌다). PIE 측정 15~38도 모두 달려서 오르내림(걷기 한계 44.7도, 35도 넘으면 경고 로그). 동선 경사로는 폭 300~400 이상 — 바로 앞 허들·맨틀의 `_L/_R` 몽타주가 캐릭터를 옆으로 2~4m 밀어 250 폭 경사로를 놓쳤다. 샘플 동작이 나와야 하는 조각은 `LevelBlock_Traversable`, 받침·다리·굴뚝은 일반 `LevelBlock` + `NoWallRun` 태그. `SizeOverride`(축마다 0이면 기본값)로 조각 위치·크기를 비율대로 바꾸고, Custom은 크기·Traversable·벽 동작 허용을 직접 정한다. 액터 위치 = 모서리(최소 X·Y)의 지붕 높이, X = 길이 방향. **자식 액터 태그는 로드·PIE 때 사라지므로 `BeginPlay`에서 다시 붙인다.** 측정용 `PropGym`(`L_FR_Rooftops` x16000~26000, y -16000~-10000, 지붕 24m): 실외기·자재 더미 맨틀, 낮은 담장·평상 허들, 계단실 오르기, 기계실 오르기+박차기, 비계 샘플 오르기, 굴뚝 벽 동작 없음, 합판 가벽·광고판 벽 달리기, 덕트·물탱크 슬라이딩 통과 모두 확인. **단독 덕트(`Duct`)도 덕트 몸통이 Traversable·벽 동작 허용**(2026-12-02, C++ `GetDefaultParts`): 옆면 앞 1.3·2.0m에서 점프하면 샘플 높은 오르기로 윗면(200cm)에 올라섬(PIE 6/6), 슬라이딩 통과 유지. 맵에 이미 놓인 오브젝트는 C++ 기본 조각을 바꾼 뒤 `VisualKey`를 `Off`로 바꿨다 되돌려 다시 조립해야 새 조각 성질이 들어간다. 광고판처럼 아래가 비어 있는 벽 때문에, 벽 달리기 판정은 "바닥 근처면 대기"를 발 높이 확인보다 먼저 한다.
- **엘리베이터 `AFRElevator` (`World/`, 2026-12-01):** 액터 위치 = 아래 정류장 발판 윗면 가운데, `TopStopOffset`·`BottomCallButtonOffset`·`TopCallButtonOffset`은 에디터 손잡이로 맞춘다. 발판 가운데 버튼을 밟으면 `DepartDelay`(0.5초) 뒤 반대 정류장으로, 정류장 밖 호출 버튼은 엘리베이터가 반대쪽에 있을 때만 부른다. 이동·출발 대기 중에는 모든 버튼 무시, 누를 수 있는 버튼만 솟아 보인다. 이동하는 동안에만 Tick(smoothstep 보간, `TravelSpeed` 300). 발판은 움직이는 메시라 캐릭터는 엔진의 밟은 바닥 따라가기로 함께 움직인다(타는 중 점프해도 다시 내려섬). `NoWallRun` 태그. 버튼 겹침은 `AFRRunnerCharacter`만 반응. PIE 측정(15m): 탑승 상승·위에서 아래 호출·이동 중 반대 호출 무시·같은 쪽 호출 무시·하강 중 점프 모두 정상. Python에서는 PIE 월드에 액터를 스폰할 수 없어, 시험은 에디터 월드에 `ZZ_` 임시 액터를 놓고 PIE 후 지운다(맵 저장 안 함).
- **코스 맵 `L_FR_Course01` (3구역 도시 코스, 2026-12-01):** 설계도 `Docs/Design/course_plan.html`(생성 `Tools/LevelKit/design/gen_course_plan.py` + `course_plan_template.html`, 아티팩트로도 게시)이 기준이고, 맵은 `Tools/LevelKit/build_course01.py`가 만든다. **배치를 바꿀 때는 맵을 직접 고치지 말고 설계도 → 스크립트 표 순서로 고쳐 다시 만든다.** 스크립트 표는 **미터**(x 동, y 북), 헬퍼가 cm로 바꾼다. 실행 순서: `exec` 후 `build_base()` → `build_harlem_buildings(0, 2)`, `(1, 2)` → `build_harlem_devices()` → `build_harlem_dress(p)` ×`HARLEM_DRESS_PARTS` → `build_harlem_markers()` → `save_current_level()`(전부 약 10초, 두 번의 MCP 호출로 나누면 안전). 구역 함수는 자기 폴더(`Course01/D1/...`)를 비우고 다시 만든다. 먼저 `check_harlem()`으로 확인한다(경사로 없는 1.5m 초과 단차·크로싱 양 끝 높이 불일치·34도 넘는 경사로). `compute_layout()`은 결과를 캐시하므로 표를 바꾸면 `exec`부터 다시 한다.
  - **1구역 할렘 v3 (2026-12-01, 첫 주행 테스트 뒤 "너무 넓고 단순하다"는 피드백으로 밀도 상승):** 3열 × 6행 블록(`H_COLS`/`H_ROWS`: 블록 64 × 29m, 옆길 7m, 애비뉴 10m / 고가 철도 애비뉴 14m), 공원 `H_PARK`, 배경 `H_EMPTY`. 블록마다 남·북 줄집 줄(깊이 12m) + 가운데 5m 뒷마당(그냥 점프). 줄마다 9~18m 건물로 나누고(`split_row`), 지붕은 줄 기본 높이(`ROW_BASE`+`COL_OFFSET`)에서 ±1.5m씩 바뀌며 줄마다 60% 확률로 2.5~3m 단차 + 경사로. `CROSSINGS`(판자·비계·가벽 벽 달리기·물탱크 발판·경로 위 그냥 점프 `jump`)의 양 끝 건물은 같은 높이로 고정하고, 이웃 건물 차이는 1.5m 이하로 다듬으며(`smooth`), 고정된 두 지붕 사이에 남은 1.5~3.5m 단차는 자동으로 경사로(26도). **난간은 거리 쪽 면에만 60%**(뒷마당은 점프로 넘는데, 뒤에 바닥 없는 난간은 Vault로 틈에 떨어뜨림), 크로싱이 지나는 면은 뺀다. 건물 126채 + 교회(29m, 첨탑) + 고가 철도(`H_Railway`, x 140~150m, 꼭대기 16m) + 장치 34개.
  - **할렘 옥상 꾸밈 (`build_harlem_dress`, v4 2026-12-01: "작은 기둥류가 많아 부자연스럽다" → 실제 뉴욕 옥상 구조물 위주):** ① 옥상 구조물 `STRUCTS`(지붕 5m당 1개, 최대 4개, 컨셉별 가중치 `STRUCT_WEIGHTS`, 한 종류를 12자리 시도한 뒤 바꿔 큰 구조물이 밀리지 않게): 계단실 + 나무 물탱크(계단실 3m → 탱크 3m → 꼭대기 6m, 원뿔 지붕은 계단식 상자, 발판 점프 자리), 다리 달린 물탱크 + 원뿔 지붕(다리 사이 슬라이딩, 다리는 300cm 상자에 내접하는 원통 밑에 오도록 64/206cm — 모서리에 두면 탱크 밖 허공에 섰다, 2026-12-03), 엘리베이터 기계실(6 × 4.2 × 4m), 냉각탑(3.2m + 팬 스택), 대형 공조기(4.6 × 2.2 × 1.4m 맨틀, 팬 두 개), 벽돌 굴뚝 몸체(2.4 × 0.9 × 1.6m + 연통 둘), 박공 천창(40cm 턱 + 계단식 용마루), 옥상 데크 + 퍼걸러 + 화분대, 온실(2.2m 높은 벽 오르기), 받침 위 덕트 줄(1.4m 아래 슬라이딩 + 2026-12-02부터 덕트 몸통이 Traversable·벽 동작 허용이라 옆면 앞에서 점프하면 샘플 `Climb_Start_2_5`로 위에 올라섬 — PIE: 덕트 길이 전 구간 x 5700~6300, 1.3·2.0m 앞 점프 모두 올라섬, 웅크리기 슬라이딩은 그대로 통과), 벽 달리기 가벽·광고판, 비계 2층 탑. 오를 수 있는 상자는 Custom Traversable + 벽 동작 허용. 높은 구조물은 지붕을 가로질러 2.6m 이상 지나갈 틈이 남을 때만 둔다(`_passage_ok`). ② 달리는 띠(줄 가운데 ±2m) 안에 낮은 장애물을 가로로 5~9m 간격(허들·맨틀·천창·덕트 슬라이딩), 건물 동서 끝 2.5m 안에는 두지 않음. ③ 띠 밖에 작은 꾸밈은 지붕 8m당 1개만(해치·배기팬 위주, 가는 배기 파이프·화분은 드물게, 빨랫줄·흩뿌린 굴뚝은 뺌). 크로싱 착지 지점·경사로·장치 둘레(`_keepouts`)는 비운다. 배치 결과: 계단실+물탱크 36, 공조기 36, 굴뚝 몸체 64, 박공 천창 44, 가벽 25, 광고판 8, 덕트 줄 17, 데크 14, 온실 10, 비계 탑 8, 냉각탑 4, 다리 달린 물탱크 4, 기계실 2, 띠 장애물 60, 작은 꾸밈 138 (맵 전체 액터 2960개).
  - 본 경로: 남쪽 줄 → 판자 다리(애비뉴) → 뒷마당 점프 → 비계 다리(옆길) → 뒷마당 점프 → 철도로 뛰어내려 북쪽 질주 → 비상계단(`FIRE_ESCAPE`: 철도 위 경사로 +2.5m → 데크 18.5m → 지붕 22m 벽 오르기) → 동쪽 출구. 북쪽 길: x 24m 열을 따라 뒷마당 점프·옆길(판자·비계·가벽 벽 달리기)로 교회 옆까지 → 애비뉴 비계 → 철도 위 판자 다리 → 남쪽으로 내려와 출구. 어려운 길: 경사로 → 데크 → 물탱크(+5m)에서 10m 애비뉴 점프(보너스) / 철도 위 보너스. 디버그 순간이동 1~4 = 할렘 출발 / 철도 / 교회 북쪽 / 할렘 출구. **주행 테스트는 사용자가 직접 한다(2026-12-01 결정).**
  - **구역 공통 엔진 `District` (2026-12-01):** 구역마다 `District(...)` 하나(`HARLEM`, `SHOPS`). 줄(rows) → 건물 나누기(`seg`) → (선택) `clip`으로 잘라 내기 → 붙어 있는 건물끼리 run → 높이(`height_mode` 'walk' 할렘: 줄 기본값에서 걷기 / 'field' 상점: `base_fn(x, y)` 높이장) → 크로싱·고정 높이 → `smooth`(run 안 1.5m, `ns_max_step`이 있으면 붙은 남북 줄 차이 제한) → 경사로. 메서드: `layout`/`check`/`roof_of`/`device_list`/`build_buildings(part, parts)`/`build_devices`/`build_dress(part, parts)`. 할렘 함수(`compute_layout`, `build_harlem_*`, `check_harlem`)는 그대로 쓸 수 있고, 엔진으로 옮긴 뒤에도 할렘 결과가 해시까지 같음을 확인했다(같은 랜덤 키·순서). 크로싱 종류: plank, scaffold, gantry(난간 + 한쪽에 벽 달리기용 간판, 긴 표지 다리), wallrun(남북·동서), tank, jump, drop.
  - **2구역 상점 지구 (`SHOPS`, 2026-12-01):** 할렘의 밀도 교훈을 처음부터 적용해 설계도(블록 90 × 55m)보다 줄였다: 3열 × 5행 블록 64 × 42m(`S_COLS`/`S_ROWS`, 옆길 7m, 애비뉴 10m), 갈 수 있는 블록 10개(`S_PLAYABLE`), 블록마다 등을 붙인 14m 줄 세 개(S/M/N, 남북 지붕 차이 4m 이하 = 벽 오르기). 브로드웨이 대각선(`S_BROADWAY` (226,40)→(458,230), 폭 12m)에 닿는 건물은 **띠 밖 부분만 남기고 잘라**(`_shop_clip`, 6m 미만 조각은 버림) 계단식 건물 면이 되고, 애비뉴와 만나는 삼각형 빈터가 광장 두 곳이다(처음엔 건물을 통째로 빼서 브로드웨이 너머 틈이 40~60m가 됐다). 지붕은 `_shop_base`로 남서 27 → 북동 43m. 할렘 출구(24m) → 역 지붕(`STATION` x 216~236, 25.5m) → 첫 상점(27m, `S_FIXED`)은 맨틀 두 번. 크로싱 `S_CROSSINGS`: 본 경로 = 브로드웨이 표지 다리 1(gantry 21m, x 285) → 남동쪽 상점가를 판자·비계로 → 표지 다리 2(x 421) → 북동쪽 출구(436, 231), 북쪽 길 = 북서쪽 격자를 판자·비계로, 어려운 길 = 물탱크 발판(애비뉴 10m)·옆길 벽 달리기(보너스 각 1). 난간은 거리 쪽 60% + run 끝 50%(브로드웨이·광장·애비뉴 쪽). 구조물 가중치 `S_STRUCT_WEIGHTS`(광고판·공조기·냉각탑·기계실·천창 위주). 결과: 건물 107 + 역, 경사로 9(26도), 장치 37, 구조물 267(광고판 31, 공조기 46, 냉각탑 23, 기계실 20 …), 맵 전체 액터 5841개. 디버그 순간이동 5~8 = 상점 입구 / 표지 다리 1 / 상점 북쪽 / 상점 출구. 실행: `SHOPS.build_buildings(0, 2)`, `(1, 2)` → `SHOPS.build_devices()` → `SHOPS.build_dress(p, 3)` ×3 → `build_shops_markers()` → 저장. 상점 구역이 좁아진 만큼 설계도의 고층 구역과 도착 타워 자리를 서쪽으로 172m 옮겼다(`SHIFT3`, `GOAL_TOWER` x 580). 설계도의 "백화점 유리 천창 내리막 슬라이딩"은 아직 만들지 않았다.
  - **3구역 고층 빌딩 (2026-12-01):** `District` 엔진을 쓰지 않고 표 `D3_BUILDINGS`(타워마다 셋백 층을 각자 거리에서 서는 `AFRBuilding`으로 겹쳐 쌓음, 면별 난간 문자열 N/S/E/W, 리스폰 비율은 위층에 덮이지 않는 자리로 지정)·`D3_RAMPS`·`D3_LIFTS`(`AFRElevator`)·`_d3_devices()`(빔·스카이브리지·비계 다리·판자·벽 달리기 벽·옥상 크레인)로 만든다. 꾸밈은 `d3_exposed()`로 위층에 덮이지 않은 6m 이상 조각에만 `_dress_roof`를 돌린다(`D3_WEIGHTS`: 공사장·타워). 본 경로: 상점 출구 `S_c2r4N_6`(42m, 동쪽 난간 없음)에서 철골 빔(28m, 가운데 받침 하나) → 포디움 42 → 호이스트 42 → 60 → 타워 1 셋백 60 → 63.5(오르기) → 67(경사로) → 70(오르기) → 스카이브리지 지붕 → 타워 2 70 → 71.5(맨틀) → 74(오르기) → 비계 다리 → 목표 타워 74 → 77.5 → 80 → 83.5(오르기) → 85(맨틀) → 곤돌라 85 → 97 → 헬기장 100(오르기, `ROLE.GOAL`). 우회길: 타워 1(60) → 옆길 벽 달리기 → 타워 3 셋백(60 → 74, 오르기·경사로 둘씩) → 판자 → 목표 타워 74. 어려운 길: 타워 2 옥상 크레인(오르기 세 번, 80m) 팔 위를 걸어 목표 타워 80m(보너스). 엘리베이터 사이 단차는 모두 3.5m 이하(`check_highrise()`). 실행: `build_highrise_buildings(0, 2)`, `(1, 2)`(첫 호출이 `Goal_TowerPlaceholder`를 지움) → `build_highrise_devices()` → `build_highrise_dress(p, 3)` ×3 → `build_highrise_markers()` → 저장. 결과: 건물 28, 장치 19, 꾸밈·마커 357, 맵 전체 액터 7405개. 디버그 순간이동 9 = 고층 입구, 10 = 목표 타워(슬롯은 10까지라 11번 이상은 없음). PIE: 호이스트·곤돌라가 실제 맵에서 캐릭터를 태우고 올라감 확인.
  - **1구역 v1·v2(직선 줄집, 2026-12-01 이전)의 측정·교훈:** 내려선 직후 덕트는 착지 지점에서 2m 이상 띄운다(질주로 100cm 내려서면 약 4m 날아감, 공중 웅크리기는 무시됨). 계단실 발판(+3.5m) 가장자리에서 8m 갭을 달리기 속도로도 넘었다. 꾸밈은 고정 시드로 흩뿌리되 달리는 띠(줄 가운데 ±2.5m)·크로싱·장치 둘레를 피한다.
- **PCG 배경 건물 (2026-12-01):** 에셋은 Fab 무료 팩 **City Sample Buildings**(`Content/CitySampleBuildings/`, 약 14.3GB, 5.4판). `Content/FreeRunner/` 밖이라 Git에 없으므로 **다른 PC에서는 Fab(에디터 Fab 탭)에서 먼저 설치**해야 배경이 보인다. 완성 건물은 `Building/Library`의 Packed Level Actor 블루프린트(`BPP_*`)이고, 크기는 `BG_CATALOG`(yaw 0 기준 액터 원점 대비 경계, m — 액터 바운드는 쓸모없어 ISM 인스턴스로 쟀음)에 있다. 흐름: `build_course01.py`의 `bg_layout()`이 배경 블록(`BG_INNER`: 할렘 빈 블록·상점 비플레이 블록·3구역 남쪽 필지, `BG_REGIONS`: 맵 둘레를 거리 10m 블록으로 나눔)을 줄로 나눠 건물을 차례로 채움(코스 건물과 4m, 브로드웨이 띠 제외, 코스 옥상 12m 안이면 15m 이상 높게, 출발 → 목표 시야선 45m 안은 그 높이 - 6m 아래) → `build_background_table()`이 `/Game/FreeRunner/PCG/DT_BackgroundPlacements`(`FFRBackgroundPlacementRow`: Transform + BuildingClass)를 채움 → `PCG_FR_Background`(Load Data Table(Point, Transform → $Transform) → Spawn Actor(BuildingClass 속성, No Merging, 태그 `FRBackground`))를 맵의 `Background_PCG` 볼륨(태그 `FRBackground`, `Course01/Background`)이 생성. 결과 건물은 PCG가 관리하는 `PCG_FR_Background_Generated` 폴더에 있다. 배치를 바꾸면 표를 다시 채우고 볼륨을 다시 생성한다(직접 옮기지 않음). **배경 착지:** `AFRRunnerCharacter::OnMovementModeChanged`가 Walking이 될 때 바닥 컴포넌트·액터의 `FRBackground` 태그를 보고 `UFRRunSubsystem::NotifyLandedOnBackground` → 패널티·연출 없이 다음 틱(`RespawnTimer`) 직전 옥상으로. 결과: 배경 126채(할렘 68, 상점 24, 고층 34, 최고 152m — 처음 최고 420m는 "너무 크다"는 피드백으로 `BG_HEIGHT_BY_X`를 18~65 / 35~140 / 55~170m로 낮춤), 배치 오차 5cm, PIE 약 100fps, 배경 옥상(NYH 48.8m) 착지 → 출발 옥상 복귀 확인. 첫 PIE는 새 메시·셰이더 로딩으로 몇 분 걸린다. `SceneCaptureToolset.Capture` 결과 이미지는 `image['data']`(base64).
- **목표 빛 기둥 `AFRGoalBeacon` (`World/`, 2026-12-01):** 헬기장 가운데(밑동 = 액터 위치)에 원기둥 메시 + 포인트 라이트, 충돌·그림자·Tick 없음. 머티리얼 `/Game/FreeRunner/Materials/M_FR_GoalBeam`(Unlit·Additive·양면, `Color`·`Intensity` 파라미터, 가장자리를 프레넬로 흐림)을 `BeamMaterial`로 넣으면 `OnConstruction`이 색·밝기를 MID로 적용한다. `build_highrise_markers()`가 `build_goal_beacon()`으로 놓는다(`D3_BEACON`: 높이 300m, 반지름 3m, 밝기 6 — 20이면 흰색으로 날아감). 출발 옥상(약 640m)과 상점 출구에서 보이는 것을 캡처로 확인.
- **코스 겉모습 재질 (2026-12-01, 아트 분위기 1단계: 재질만):** `AFRBuilding`·`AFRRooftopProp`의 `SurfaceMaterial`을 `World/FRSurfaceMaterial.h`(`ApplyToChild`: 자식 액터의 모든 스태틱 메시 슬롯에 재질, 샘플 블록 치수 글자 숨김)가 `OnConstruction`·`PostRegisterAllComponents`(로드 때 자식이 다시 만들어진 뒤)·`BeginPlay`(PIE)에서 씌운다. 충돌·판정은 그대로. 재질은 `M_FR_Surface`(월드 정렬: 옆면은 X/Y 평면 투영, 윗면(법선 Z > 0.7)은 지붕 텍스처, `WallTex`·`RoofTex`(City Sample 가상 텍스처라 샘플러 `Virtual Color`)·`WallTint`·`RoofTint`·`WallScale`·`Roughness`·`Metallic`, 노멀맵 없음) + `MI_FR_BrickRed/Beige/Yellow/Grey`·`Limestone`·`Granite`·`Concrete`·`PaintedMetal`·`WoodTank`. City Sample 텍스처는 원래 옅어서 틴트로 색을 올렸다. 배정은 `build_course01.py`의 `apply_course_materials(part, parts)`(코스 폴더의 건물·오브젝트, 라벨로 정해진 규칙 선택: 건물은 `MAT_BY_CONCEPT`, 오브젝트는 종류·구조물 이름 `MAT_BY_STRUCT`, 철도·교회·역은 `MAT_BY_LABEL`) — 액터를 움직여 construction을 다시 돌린다(3165개 약 28초). 코스를 다시 만들면 이 함수도 다시 돌린다. MI는 City Sample 텍스처를 참조하므로 팩이 없으면 재질이 비어 보인다.
- **건물 외벽 창문 (2026-12-02, 맵 아트 2단계):** 건물은 `M_FR_Facade`(월드 정렬 벽·지붕 + Custom 노드 창문: 벽 방향 좌표를 `WindowSpacing`, 높이를 `FloorHeight`로 나눠 칸마다 창(`WindowWidth`·`WindowHeight`·`SillHeight`)과 창틀(`FrameWidth`)을 그리고, `GroundFloorZ`(3.8m) 위·`RoofZ - TopMargin`(1.6m) 아래에만, 칸 해시 < `LitRatio`면 `LitColor × LitIntensity` 발광) 인스턴스 `MI_FR_Facade_*`(주거 벽돌 4종: 층 3.3m·창 0.85m, 사무 석재·벽돌: 3.6m·1.2m, 타워 화강암·석재: 3.8m·1.3 × 2.4m, 공사장 콘크리트: 큰 개구부·불 없음, `LitIntensity` 1.2 — 4는 하얗게 날아감)를 쓴다. `AFRBuilding::ApplySurfaceMaterial`이 건물별 MID(`SurfaceMID`, Transient)를 만들어 `RoofZ`(액터 Z + `RoofHeight`)와 `FacadeSeed`(이름 해시)를 넣는다 — 그래서 난간·지붕 바로 아래에 창이 걸리지 않고 건물마다 불 켜진 창이 다르다. 배정은 `MAT_BY_CONCEPT`(건물 → 외벽 MI), 오브젝트는 기존 `MI_FR_*` 그대로. 철도는 금속, 교회는 창 없는 석재. **창문 반짝임·겹침 수정 (2026-12-02, 사용자 피드백 "겹친 건물 유리창이 계속 글리칭"):** ① 창문 무늬 HLSL은 스크립트 `FACADE_WINDOW_PART`(아래 재질 생성기의 일부). 딱딱한 `step()` 경계가 멀리서 깜빡여, 경계를 `fwidth`(감싸지 않은 연속 좌표 기준)로 1픽셀 블렌드하고 창 한 칸이 몇 픽셀보다 작아지면 창·창틀·불 켜진 창 마스크를 면적 평균으로 흐린다. ② 3구역 타워는 층마다 거리부터 선 건물이라 셋백이 없는 면에서 아래층과 위층 외벽이 같은 평면에 겹쳐 z-fighting(29쌍). `M_FR_Facade`에 정적 스위치 `Recessed` + `RecessDepth`(픽셀 깊이 오프셋)를 넣고, `_recessed_buildings()`가 "같은 면을 공유하며 겹치는 더 높은 건물 수" N을 세어 `MI_FR_Facade_*_Recessed<N>`(4cm × N 뒤로)을 씌운다 — 같은 깊이면 A < B < C 쌓임에서 A와 B끼리 다시 겹치기 때문. 쓰는 조합만 만든다(`build_recessed_facades()`, 11개). 스위치가 꺼진 MI는 깊이 오프셋 순열을 컴파일하지 않는다. **재질 사실감 1단계 (2026-12-02, 사용자: "배경보다 질감이 덜 사실적"):** `M_FR_Surface`·`M_FR_Facade`는 이제 `build_world_materials()`가 통째로 다시 만든다(**재질을 에디터에서 직접 고치지 않는다**, 파라미터 이름은 그대로라 MI는 유지). 월드 정렬 투영(벽은 X/Y 평면 중 면이 보는 쪽, 지붕은 위) + 노멀맵(`WallNormal`/`RoofNormal`, 가상 텍스처 노멀 샘플러, 월드 노멀로 변환해 `TangentSpaceNormal` 끔 — 접선 틀을 표면에 투영해 경사·원통 조각에도 맞음) + AORMD(`WallMasks`/`RoofMasks`: R = AO, G = 거칠기 변화) + 큰 얼룩 색 변화(`MacroStrength`). 외벽만: 바닥 쪽 때(`GroundGrime`, `GrimeGroundHeight` 6m), 지붕선 아래·창턱 아래 빗물 자국(`Drip` = `T_GrimeDrip_Detail_Mask`, `DripStrength`), 유리 반사(`GlassRoughness`) + 가짜 방 내부(인테리어 매핑: 창 칸마다 깊이 `RoomDepth` 상자, 뒷벽·옆벽·바닥·천장 명암, 방마다 밝기 다름) + 창 안쪽 그림자 띠(`RevealWidth`). 낮에는 불 켜진 방이 흰 판처럼 빛나서 방 색 `LitColor × 0.45`, 발광 × 0.35로 낮췄다. MI별 노멀·AORMD는 `WM_MAPS`(벽 텍스처 이름 접두사 → 맵) → `apply_material_maps()`, 유리는 노멀·AO 끔. 삼나무는 따뜻한 햇빛에 주황으로 떠서 회색빛 낡은 목재 틴트(0.36, 0.34, 0.32). 성능: 출발 옥상 프레임 중앙값 10.2ms → 9.4~9.8ms(변화 없음, 처음 PIE는 셰이더·텍스처 로딩으로 13ms). 실행 순서: `build_world_materials()` → `build_surface_materials()` → `apply_material_maps()` → `build_recessed_facades()`.
- **거리 바닥 (2026-12-02, 맵 아트 5단계):** 겉모습만: `Street_Floor`(충돌) 위 1cm에 아스팔트 판 하나, 그 위에 15cm 인도 판(`Course01/Street`, 충돌·그림자 없음 — 거리는 낙하 영역이라 밟지 않음). 인도 = 할렘 블록 전체(뒷마당은 포장 마당) + 나머지 코스 건물·배경 건물 바닥을 1.8m(`STREET_SIDEWALK`) 키운 사각형(276장, 겹치는 부분은 같은 월드 정렬 재질이라 티 나지 않음). 고가 철도·역 밑은 아스팔트. 재질 `M_FR_Paving`(위에서 투영한 City Sample 텍스처 × `Tint`, `JointSpacing`마다 줄눈) + `MI_FR_Asphalt`(설치한 팩에 아스팔트 텍스처가 없어 더러운 콘크리트를 어둡게)·`MI_FR_Sidewalk`(1.5m 줄눈). 실행: `build_street_materials()` → `build_street()`(폴더를 비우고 다시 만듦) → 저장. 횡단보도·가로등·가로수는 아래 거리·공원 꾸밈 PCG가 덧붙인다. 오프스크린 Lit 캡처에서는 거리가 그늘에 묻혀 새까맣게 나오므로 확인은 `BaseColor` 모드로 했다.
- **거리·공원 꾸밈 PCG (2026-12-03, 사용자: "빈 공간이 어색하다, 나무·도로 느낌, PCG로 성능 이득"):** 겉모습만(모두 충돌 없음). 스크립트 `street_dress_rows()`가 코스 지형에서 행을 만들고 → `/Game/FreeRunner/PCG/DT_StreetDress`(`FFRStreetDressRow`: Transform·Mesh·`bCastShadow`·`EndCullDistance`, `World/FRBackgroundTypes.h`) → `PCG_FR_StreetDress`(Load Data Table → Add Attribute `WPODisableDistance` → Static Mesh Spawner, 메시는 `Mesh` 속성) → 맵의 `StreetDress_PCG` 볼륨(`Course01/Street`)이 인스턴스를 만든다(액터 없이 메시·설정 조합마다 ISM 하나, 9개). 내용: 인도 가로수(10m 간격 Aspen)·가로등(26m, `SM_Lamp_1` ×2), 할렘 공원(`SD['park']`: 포장 + 잔디 4칸 `Park_*` 판, 십자 길, 나무 Oak·Aspen·Pine, 벤치·휴지통·공원 등), 교차로 횡단보도·10m 애비뉴 노란 점선(`SM_FR_RoadPaint*` = 엔진 큐브 복제 + `MI_FR_RoadPaint*`). 그림자·컬링은 그룹(`SD_GROUPS`)별: 나무·가로등 그림자 켬, 소품 300m·작은 것 120m·노면 표시 150m에서 컬링. **흔들리는 Nanite 나무(WPO)는 비싸다** — 그대로면 공원 쪽 +3.7ms, `WorldPositionOffsetDisableDistance` 40m(`SD_WIND_RANGE_CM`)로 +1.7ms(공원 12.7 vs 11.0ms, 출발 옥상은 차이 없음 12.2ms). 바닥: `MI_FR_Grass`(GrassMat `IM_GrassMat_Inst3` — 1은 돌길, 2·5는 맨흙. **GrassMat·AsphaltMat 재질은 `Tile U`/`Tile V`가 효과가 없고 `Tile UV`만 반복 크기를 바꾼다** — Tile U/V 12로는 잔디 잎이 팔 길이만큼 커 보였다(2026-12-03 피드백), `Tile UV` 4), 차도 `MI_FR_AsphaltRoad`(= `M_FR_Paving` + `Textures/Road/T_AsphaltRoad_BaseColor`: 팩 아스팔트를 1024로 줄인 가상 텍스처, 원본 PNG는 `Import/Road/`). **팩 아스팔트 MI를 1km 판에 그대로 쓰면 Tile U/V를 줘도 몇 m짜리 흐린 얼룩으로 보였다** → 텍스처만 가져와 월드 투영 재질에 넣음(4096 그대로 복제하면 63MB라 줄임). **교회 첨탑 `H_ChurchSpire`**(3 × 3 × 16m 굴뚝 상자)는 구리색 상자 하나라 "알 수 없는 초록 기둥"으로 보였다 → 비주얼 키 `ChurchSpire`: 석회암 탑 + 코니스 두 단 + 종루 개구부(어두운 판 두 장을 십자로 관통시켜 돌 모서리를 남김) + 구리 원뿔 첨탑. 옥상 오브젝트 비주얼은 후보 하나에 **조각 6개까지**(`FRRooftopProp.cpp` `MaxVisualPieces`) — 넘는 조각은 조용히 빠진다. PCG 주의: Static Mesh Spawner의 `staticMeshComponentPropertyOverrides`는 메시 선택기를 `PCGMeshSelectorByAttribute`로 바꾼 **다음** `UpdateNode`로 넣어야 한다(같은 AddNode에서는 CanEditChange 거부), DT의 Mesh는 패키지 경로가 아니라 전체 객체 경로(`/Game/.../SM_X.SM_X`)여야 인스턴스가 생긴다, `PCGComponent`는 Python에 generate가 없어 `cleanup_local(True)` + PCGToolset `ExecuteGraphInstance`로 다시 만든다. 엔진 큐브는 기준점이 가운데라 노면 표시 높이는 가운데 기준(처음엔 아스팔트 면에 묻혀 안 보였음). 실행: `build_street_dress_assets()` → `build_grass_material()` → `build_road_material()` → `build_park_ground()` → `build_street_dress_table()` → `await build_street_dress_pcg()`(처음, 이후 `await regenerate_street_dress()`) → 저장. **에셋 출처(Git 밖, 다른 PC는 Fab에서 설치, 에디터 MCP `FabToolset.InstallFabListing`으로 받을 수 있음):** `DZ_Assets`(DZ Sample Trees), `Mega_Street_Props_Pack`·`GrassMat`·`AsphaltMat`은 CC-BY라 배포 때 크레딧(MeikWModels, Stone Material)이 필요하다.
- **조명 (2026-12-02, 맵 아트 6단계, 사용자 선택: 맑은 늦은 오후):** 샘플 `LevelVisuals`(구성 스크립트가 안개·스카이라이트 값을 자기 값으로 되돌리고, 큐브맵 스카이라이트·수동 노출이라 그늘이 새까맸음)를 빼고 `build_lighting()`이 `Course01/Lighting`에 직접 놓는다(`build_base`도 이걸 부름): 해(남서쪽 35도, 빛이 북동쪽 = 동쪽으로 달리는 플레이어 뒤 왼쪽, 10 lux, 5200K), `SkyAtmosphere`(하늘 밝기 ×2 — 10 lux 해에서는 기본값이 해 질 녘처럼 어두움), 실시간 캡처 스카이라이트, 높이 안개(0.012, 감쇠 0.03, 40m부터), 범위 없는 후처리(자동 노출 EV100 0.5~2 — 프로젝트가 확장 휘도 범위를 쓰므로 EV 단위, 처음 넣은 8~13은 밤처럼 어두웠다). 값은 `LIGHT` 표. **판단은 PIE + `CaptureGameViewport`로 한다** — 오프스크린 `Capture`는 노출 적응이 없어 같은 장면도 새까맣게 나온다. 목표 빛 기둥 `M_FR_GoalBeam`은 카메라 7m 안에서 사라진다(`PixelDepth`로 7~32m 페이드) — 헬기장 가운데에 서면 카메라가 기둥 안에 들어가 화면이 노랗게 덮였다.
- **옥상 오브젝트 메시 (2026-12-02, 아트 분위기 2단계):** `UFRPropVisualSet`(`World/FRPropVisualSet.h`, `UPrimaryDataAsset`: 키 → 후보 → 조각(메시, 상자 비율 영역 `BoxMin/Max`, `Stretch`/`Uniform`, `bTileAlongX`, 회전, 재질 덮어쓰기)) = `/Game/FreeRunner/Data/DA_PropVisuals`. `AFRRooftopProp`가 `VisualKey`(비면 종류 이름, `Off`면 안 씀)로 후보를 액터 이름 해시로 골라 `Visual0~5`(`UInstancedStaticMeshComponent`, 충돌 없음)에 배치하고(`BuildVisual`, `OnConstruction`), 메시가 있으면(`HasVisual` = 인스턴스 수, 레벨에 저장되므로 로드 뒤에도 맞음) 블록 조각을 숨긴다(충돌·Traversal은 블록 그대로). 표는 `build_course01.py`의 `VIS_TABLE`(키별 메시) → `build_prop_visual_set()`, 키 배정은 `apply_prop_visuals(part, parts)`(`VIS_BY_TYPE`: 실외기·자재 더미·비계·합판 가벽·배기 파이프·배기팬·다리 달린 물탱크, `VIS_BY_LABEL`: 계단실 물탱크 몸통·원뿔 지붕, 공조기). 메시 출처(모두 `Content/FreeRunner/` 밖, Git 미추적 — 다른 PC는 Fab에서 설치): Old Air Conditioner(`/Game/StaticMeshes` 등 루트에 풀림), Construction Site Vol.1·Vol.2, City Street Props(`Deko_MatrixDemo`), 물탱크·파이프는 엔진 원기둥·원뿔 + `MI_FR_WoodTank`/`PaintedMetal`. 결과 732개, 재시작·PIE 뒤에도 유지. **Python에서 `VisualKey`를 `'None'`으로 두고 종류 이름 기본 키를 쓰면 처음 빌드에서는 열거형 이름 형식(`EFRRooftopPropType::...`) 때문에 맞지 않았다 → 마지막 `::` 뒤만 쓰도록 고쳤고, 스크립트는 키를 명시한다.** **실외기 정리 (2026-12-02, 사용자 피드백 "실외기 위 판·허공의 전선이 이상"):** 원본 `SM_OldConditioner`는 전선·스위치 상자가 본체와 같은 재질 구역이라, `GeometryScripting` 플러그인(.uproject)으로 연결 조각을 나눠 x > 47cm 조각(전선·스위치)을 뺀 `/Game/FreeRunner/Meshes/SM_FR_ACUnit`(88 × 54 × 68cm)을 만들었다. 판정 상자를 메시 비율에 맞췄다: 길 위 실외기 `LANE_OBSTACLES` (141, 86, 109) = 1대 × 1.6, 공조기 `hvac_unit` 4.23 × 0.9 × 1.1m = 3대(위의 팬 상자 두 조각 삭제). 둘 다 `Stretch`로 상자를 꽉 채운다. Fab 다운로드를 여러 개 동시에 걸면 첫 팩이 끝날 때 나머지가 취소된 적이 있어 하나씩 받는다. **나머지 구조물 (2026-12-02, 맵 아트 3단계):** 덕트(`Duct` 종류: 받침 둘 + 눕힌 원기둥, `duct_run` 3번 조각 `DuctTube`), 냉각탑 팬·윗판(`FanStack`), 굴뚝 연통(`Flue`, 벽돌), 천창(`Skylight`: 금속 턱 + 유리)을 엔진 기본 도형 + `MI_FR_*`로 넣었고, 박공 천창 유리 부분·온실은 `MI_FR_Glass`(푸른 회색, 거칠기 0.12 — 더 어둡게 하면 그늘에서 새까맣다). 결과 1078개. 광고판 패널은 맞는 메시가 없어 칠한 상자 그대로. **조각 회전은 Python `unreal.Rotator(roll=, pitch=, yaw=)` 키워드로 넣는다** — 위치 인자 순서가 (roll, pitch, yaw)라 목재 더미 `yaw=90`이 pitch 90(세워짐)으로 들어가 있었다. **DA를 고친 뒤 액터를 옮겨서 다시 조립하면 메시가 같은 조각은 예전 인스턴스 배치가 복원된다**(에디터 컴포넌트 인스턴스 데이터) → `apply_prop_visuals`는 `VisualKey`를 `Off`로 바꿨다가 되돌려 다시 조립한다. **장치 (2026-12-02, 맵 아트 4단계):** `_device_visual_key`가 `Devices` 폴더의 Custom 조각에 키를 준다: 판자·비계 다리 바닥·스카이브리지 옆 다리 `Plank`(목재 판재 `SM_LumberBoard_*`를 X로 나란히 — X로 긴 판자는 가로 판재 다리, Y로 긴 판자는 세로 판재 줄, 같은 조각으로 둘 다 됨), 난간 `RailX`/`RailY`(긴 축에 따라: 위·중간 원통 가로대 + 기둥 셋), 철골 빔 `IBeamX`(플랜지·웹), `Skybridge`(화강암 바닥·지붕 + 유리 띠), 크레인 운전실 `CraneCab`, 표지 다리 간판 `SignAdY`와 옥상 광고판 `BillboardFrame`(Deko `MI_StandingSignAd_*` 광고 4종을 상자 양면에, 금속 테두리). 크레인은 `MI_FR_CraneYellow`, 평형추는 콘크리트. 경사로·엘리베이터·철도·벽 달리기 벽·물탱크 발판·비상계단은 재질만 그대로. 결과 1178개. **남은 오브젝트 완성 (2026-12-02, 사용자: "실사풍 유지, 남은 것 마저 완성"):** 새 재질 `SURFACE_MIS` → `build_surface_materials()`: `MI_FR_MetalGrating`·`Galvanized`·`RustSteel`·`Cedar`·`CopperGreen`·`StoneCap`·`Soil`·`CraneLattice`·`DarkMetal`(모두 City Sample 가상 텍스처 + `M_FR_Surface`). 기본 도형 조합 키: 벽돌 몸통 + 석재 갓돌 `_capped`(계단실 `StairhouseBody`, 기계실 `MachineRoomBody`, 굴뚝 몸체 `ChimneyBody`, 낮은 담장 `LowWall`), 철문 `DoorPanel`(아연도금 문틀 + 칠한 문 + 손잡이 — City Sample 문 메시는 건물 키트 밖에서 검은 판으로 나와 쓰지 않음), 기계실 루버 `Louvre`, 냉각탑 몸체 `CoolingBody`, 덕트 받침 `DuctStand`, 온실 `GreenhouseBody`(유리 + 문턱·모서리 기둥), 옥상 해치 `RoofHatch`, 평상 `RoofBench`, 화분 `Planter`/`PlanterBox`(삼나무 벽 + 흙 — 설치한 팩에 식물 메시가 없어 흙까지만), 데크 바닥 `Plank`. 장치: 벽 달리기 벽 4개도 `SignAdY` 광고판, 재질만 바꾼 것 = 데크 기둥·경사로 삼나무, 표지 다리 바닥·물탱크 발판·비상계단 데크 금속 격자, 호이스트·크레인 몸통 `CraneLattice`, 빔 받침 녹슨 철, 교회 첨탑 산화 구리. 결과 메시 있는 오브젝트 2066개(전체 2687, 나머지는 받침·데크 기둥처럼 상자가 맞는 조각). **피드백 반영 (2026-12-02: "비계가 이중으로 얹힌 형태", "의미를 알 수 없는 구조물"):** 비계 `ScaffoldTier`는 6m Deko 비계 탑을 2m로 눌러 쓰던 것을 강관 네 개 + 철 틀 + 판재 발판으로 바꿨다(2층 비계는 그대로 두 단). 덕트(지름 1m 회색 원통 = 통나무처럼 보임)는 각진 아연도금 덕트 + 1m마다 플랜지 이음매(`SM_FR_DuctFlange`를 X로 반복) + 가는 철 받침. 계단식 상자로 흉내 낸 박공 천창·온실 지붕은 삼각 기둥 `SM_FR_Prism` 유리 지붕(아래 단 조각이 용마루 높이까지 덮고, 위 단 조각은 용마루 바)으로. 두 메시는 `build_shape_meshes()`(GeometryScripting: 엔진 큐브를 복제한 뒤 `copy_mesh_to_static_mesh`)가 만든다 — 회전 `Rotator(roll=-90, yaw=90)`이 로컬 (x, y, z) → (Y, Z, X), +90이면 뒤집힌다. 메시 있는 오브젝트 2330개.
- **게임 UI (2026-12-03, 사용자 승인 설계):** 카툰·펑키 톤(아트는 실사, UI만 카툰), 영어 + 글꼴 Bangers(OFL, 원본 `Import/Fonts/Bangers/`, Git 밖 → `/Game/FreeRunner/UI/Fonts/FontFace_Bangers`·`Font_Bangers`). `UI/`: `AFRHUD`(Tick 없음, `GM_FR`(BP)의 HUDClass = `/Game/FreeRunner/UI/BP_FRHUD` — 게임플레이 코드는 UI를 include하지 않으므로 C++ GameMode에서 지정하지 않음)가 `WBP_RunHUD`(`UFRRunHUDWidget`)와 `WBP_Finish`(`UFRFinishWidget`)를 만든다. 주행 중: 오른쪽 아래 기록 시간(주행 + 패널티 - 보너스, 1/100초가 바뀔 때만 글자 갱신)·낙하/보너스 횟수, 출발 옥상 대기 안내, 낙하 배너 "FALL +10s", 보너스를 먹으면 가운데 감탄사(`BonusExclamations` 차례로) + "-3s" 팝업과 타이머 옆 "-3s" 꼬리표. 도착: "FINISH!" + 기록 → `FinishChoiceDelay`(1.5초) 뒤 내역·순위(NEW BEST!/RANK #n)·"BACK TO START?" YES/NO 창(커서 켬, 폰 입력 끔, YES에 키보드 포커스). YES = `RestartRun`(출발 옥상), NO = 창만 닫고 도착 옥상에 남음(R 재시작 그대로). 위젯 생김새·애니메이션(`BonusPopupAnim`·`BonusTagAnim`·`FallAnim`·`IntroAnim`·`ChoiceAnim`)은 `Tools/UI/build_run_ui.py`(`build_all()`)가 통째로 다시 만든다 — **WBP를 에디터에서 직접 고치지 말고 스크립트를 고친다.** 글꼴 `UFont`의 CompositeFont는 Python으로 닿지 않아 MCP `ObjectToolset.SetProperties`(`values`는 JSON 문자열)로 넣었다. PIE 확인은 `Tools/UI/check_run_ui.py`(`ui_state()`: 위젯별 보임·글자·투명도, `ui_press('YesButton')`). **`CaptureGameViewport`는 UMG를 찍지 못하고, Windows 화면이 잠겨 있으면 Slate가 돌지 않아 위젯 Tick·애니메이션이 멈춘다**(게임 로직은 돎). 이전 `AFRDebugHUD`(캔버스 글자)는 지웠다.
- **코스 맵 필수 구성 (게임 루프):** 옥상마다 `AFRRooftopZone`(옥상 위 박스 + 리스폰 화살표, Start 1개·Goal 1개), **거리 바닥(높이 0) + 바닥 전체를 덮는 `AFRFallVolume`(높이 1~5m)**, 월드 KillZ 설정. 바닥이 있는데 낙하 영역이 일부만 덮으면 플레이어가 거리에 내려서서 갇힌다. 점수 오브젝트는 `AFRTimeBonusPickup`(겉모습: 빛나는 초록 구 `M_FR_BonusOrb` — Unlit, `Color` × `Intensity` × (프레넬 × 2 + 0.5) 발광, 그림자 없음, 생성자 `ConstructorHelpers`로 지정, 내용은 스크립트 `BONUS_ORB` → `build_bonus_orb_material()`, 2026-12-03). **C++ 생성자가 참조하는 재질은 루트 객체라 `MaterialEditingLibrary.delete_all_material_expressions`를 부르면 `!IsRooted()` 어서트로 에디터가 죽는다** — 그래서 이미 있으면 파라미터 기본값만 바꾼다(재질 식은 Python 속성으로 없어서 `ObjectIterator(MaterialExpression)`의 outer로 찾음). GameMode는 `GM_FR`(기본 Pawn `BP_FRRunner`, PC `PC_FR`, HUD `BP_FRHUD` — 아래 게임 UI 참고).
  - **안전한 리스폰 위치 (2026-12-03, 사용자 승인 설계):** 리스폰 지점은 건물마다 고정 한 점(`RespawnPointRatio`, 기본 지붕 가운데)이라 옥상 꾸밈(온실·공조기·데크·경사로·교회 첨탑 등)에 덮이면 그 안에 끼었다(코스 옥상 264곳 중 98곳). `UFRRunSubsystem`이 낙하 리스폰·R 재시작 때 `AFRRooftopZone::FindSafeRespawnTransform`(캡슐 크기, 리스폰할 때만 호출)을 쓴다: 리스폰 지점 → 둘레 1m 간격 고리 6개(고리마다 6×번호 후보)를 차례로, 영역 가장자리에서 캡슐 반지름 + 60cm 안쪽만, 위 5m에서 내려 쏜 Pawn 채널 트레이스가 지붕 높이 ±30cm의 걷는 바닥(법선 Z 0.7 이상)에 닿고(오브젝트 윗면·틈 제외) 캡슐(+15cm)이 막는 것과 겹치지 않는 첫 자리. 없으면 원래 지점 + 경고 로그. EQS는 비동기·내비 메시 없음·캡슐 겹침 테스트 없음이라 쓰지 않았다. 점검 `Tools/LevelKit/check_respawn.py`: `blocked_respawn_points()`(에디터 월드에서 화살표 자리가 막힌 옥상), `await respawn_test([...])`(PIE에서 그 옥상에 내려선 뒤 떨어뜨려 리스폰 자리 확인). PIE: 막힌 옥상 7곳 모두 1~2m 옆 빈 지붕에 리스폰.
  - **낙하 탈락 연출 (2026-11-28):** `UFRRunSubsystem::NotifyFell` → 주행 시간 정지·패널티 → `AFRRunnerCharacter::EnterFallRagdoll`(동작 취소, 이동 끔, 폰 입력 끔, 캡슐 충돌 끔, **메시를 캡슐에서 떼고** `Ragdoll` 프로필로 물리 시뮬레이션, 캡슐은 매 프레임 골반 위치로 이동해 카메라가 따라감, `FallPostProcess` 회색·비네트를 실제 시간 0.4초에 걸쳐 켬) + 전체 시간 배율 0.25(`AFRGameMode::FallSlowMoTimeDilation`)를 실제 1.5초(`FallSlowMoSeconds`, 타이머엔 배율을 곱함) → 정상 속도 0.5초(`RespawnDelaySeconds`) → 리스폰. HUD 가운데 "FALL +10s". 리스폰은 **옥상으로 옮긴 뒤에** 랙돌을 푼다(거리에서 캡슐 충돌을 켜면 낙하 영역과 다시 겹쳐 낙하가 반복된다). R 재시작·디버그 순간이동은 연출을 즉시 취소한다. 메시를 붙인 채 캡슐을 옮기면 랙돌이 끌려가 바닥을 뚫는다. 랙돌을 풀 때는 `InitAnim(true)` + `ResetAnimInstanceDynamics`로 애님 인스턴스를 새로 시작한다. 랙돌 동안 메시 컴포넌트가 몸을 따라 기울어, 애님 그래프(Offset Root Bone 등)가 월드 기준으로 기억한 기운 상태 때문에 리스폰 직후 누운 자세가 남았다(2026-11-28).
  - 맵 테스트용으로 기록이 저장되면(`Saved/SaveGames/FreeRunnerRecords.sav`) 테스트 후 지운다.
- **모션 매칭 데이터 재빌드:** PoseSearch 데이터베이스를 바꾸면 에디터에서 인덱스 재빌드가 일어난다. 재빌드 중에는 PIE 결과를 판단하지 않는다.
- **Gameplay Tag:** C++에서 쓰는 태그는 Native Gameplay Tag(`UE_DECLARE_GAMEPLAY_TAG_EXTERN` / `UE_DEFINE_GAMEPLAY_TAG`)로 한곳(예: `Core/FRGameplayTags.h/.cpp`)에 모아 정의한다. 문자열 `FName`으로 태그를 직접 요청하지 않는다.

---

## 7. 주석 및 로그 규칙
- **주석은 한글로 작성한다.** 헤더의 공개 API(클래스, `UFUNCTION`, `UPROPERTY`)에는 `/** */` 형식의 설명 주석을 단다. (에디터 툴팁으로 표시됨) 코드를 그대로 읽어 주는 주석은 쓰지 않고 "왜"를 설명한다.
- **소스 파일 인코딩:** 한글 주석이 들어간 `.h/.cpp`는 **UTF-8(BOM 포함)**으로 저장한다. 한국어 Windows(CP949)의 MSVC에서 BOM 없는 UTF-8 한글 주석은 C4819 경고나 줄 깨짐에 따른 컴파일 에러를 일으킬 수 있다.
- **코드 포맷 (2026-12-02):** C++ 포맷은 루트 `.clang-format`(Epic 스타일: 탭, Allman, 120열, 네임스페이스 안 들여쓰기, 한글 주석 줄바꿈 안 함)을 따른다. `.h/.cpp`를 고쳤으면 커밋 전에 `Tools\Lint\FormatCode.bat <고친 파일...>`로 포맷하고(인자 없으면 `Source/` 전체), `--check`로 확인한다(0 = 모두 맞음, 1 = 안 맞는 파일 있음, 2 = clang-format 없음). clang-format은 VS 구성 요소 "C++ Clang tools"(`.vsconfig`)에 들어 있다. 포맷은 공백만 바꾸므로 BOM·줄 끝은 유지된다. 설정을 바꾸면 전체를 다시 포맷해 기능 변경과 섞지 않고 `Chore:` 커밋으로 따로 올린다. clang-tidy는 도입하지 않기로 했다(2026-12-02 사용자 결정): MSVC 컴파일 DB와 호환되지 않아(UBT `GenerateClangDatabase`는 별도 Clang 설치 필요, MSVC 옵션 DB는 clang-tidy가 읽지 못함) 설치·오탐 정리 비용에 비해 지금 코드 규모에서 얻는 게 적다.
- **`.bat` 파일:** CRLF 줄바꿈, 메시지는 영어로 쓴다. (cmd.exe가 콘솔 코드 페이지로 읽어 비ASCII 문자가 깨질 수 있다)
- **전용 로그 카테고리:** 게임플레이 로그에는 `LogTemp`를 쓰지 않고 다음 카테고리를 쓴다. 정의 위치는 `Core/FRLogChannels.h/.cpp`
  - `LogFR` : 일반 / 게임 흐름
  - `LogFRMovement` : 이동·파쿠르(Traversal, 점프, 벽 달리기 등)
  - `LogFRGameplay` : 게임 루프(체크포인트, 타이머, 리스폰)
- **로그 레벨:** 매 프레임 또는 빈번한 로그는 `Verbose`/`VeryVerbose`, 비정상 상황은 `Warning`, 진행 불가 상황은 `Error`로 남긴다. 로그 메시지는 한글을 써도 된다.
- 개발용 검증은 `ensure()`/`ensureMsgf()`, 절대 일어나면 안 되는 조건은 `check()`를 사용한다.

---

## 8. 싱글플레이 전용 규칙
- `Replicated`/`ReplicatedUsing` 프로퍼티, `Server`/`Client`/`NetMulticast` RPC, `GetLifetimeReplicatedProps` 구현을 작성하지 않는다.
- `HasAuthority()` 분기, `IsLocallyControlled()` 같은 네트워크 분기 코드를 새로 추가하지 않는다. (샘플에 이미 있는 것은 그대로 둔다)
- 저장/로드는 `USaveGame` 기반 로컬 저장을 전제로 한다.
- 이 방침을 바꿀 때는 사용자 결정이 필요하다.

---

## 9. 샘플 에셋 취급
- `Content/` 중 `Content/FreeRunner/` 밖의 폴더는 **GASP 샘플이며 참고·기반용**이다.
- 샘플 에셋의 이름 변경·이동·삭제는 다른 에셋의 참조가 깨질 수 있고 Git으로 복구할 수 없으므로(3장) 1장의 승인 대상이다. 필요하면 복제해서 쓴다.
- 샘플을 지우는 정리 작업(사용하지 않는 MetaHuman, 예제 레벨 등)은 용량 정리가 필요할 때 사용자 승인 후 한꺼번에 진행한다.

---

## 10. 자동화된 빌드 검증 (Automated Build Verification)
C++ 소스 코드(`Source/`)나 `.Build.cs`/`.uproject`를 수정한 후, Git에 커밋하거나 사용자에게 완료를 보고하기 전에 **반드시 다음 스크립트로 컴파일 에러가 없는지 스스로 검증한다.**

- **실행 명령어 (프로젝트 루트에서):** `cmd /c ValidateBuild.bat` (PowerShell에서는 `.\ValidateBuild.bat`)
- **빌드 대상:** `FreeRunnerEditor` / `Win64` / `Development`
- **결과 코드:**
  - `0` = `[SUCCESS]` 빌드 성공
  - `1` = `[FAIL]` 컴파일/링크 에러 -> 에러 핸들링 루프 진행
  - `2` = `[ENV]` 엔진 경로를 찾지 못하는 등 환경 문제 -> 루프 없이 즉시 사용자에게 보고
  - `3` = `[LIVECODING]` 에디터의 Live Coding이 활성화된 상태 -> 루프 없이 사용자에게 에디터 종료 또는 에디터 내 Live Coding 컴파일(`Ctrl+Alt+F11`)을 요청
- **전체 로그 위치:** `Saved/ValidateBuild/LastBuild.log` (콘솔 출력이 잘렸을 때 참고)
- **기타 스크립트:** `Tools/Build/BuildGame.bat`(게임 타깃, 에디터가 켜져 있어도 가능), `Tools/Build/PackageGame.bat`(패키징), `Tools/Build/RebuildAndRestartEditor.bat <EditorPID>`(에디터 종료 -> 빌드 -> 재시작)
- **에러 핸들링 루프:**
  1. 결과가 `1`이면 로그에서 **첫 번째 에러부터** 분석한다. (뒤쪽 에러는 앞 에러의 연쇄인 경우가 많다)
  2. 원인 코드를 수정하고 `ValidateBuild.bat`을 다시 실행한다.
  3. `[SUCCESS]`가 나올 때까지 반복하되, **최대 5회**까지만 시도한다. 5회 안에 해결되지 않으면 멈추고 로그 요약과 함께 보고한다.
- **금지 사항:** 빌드를 통과시키려고 기능 코드를 삭제·주석 처리하거나, `#pragma warning(disable)` 등으로 경고를 억제하거나, 다른 파일의 무관한 코드를 수정하지 않는다.
- **예외 상황:** 코드 수정만으로 해결되지 않는 링커 에러, UHT(`.generated.h`) 에러, 엔진 내부 매크로 모호성 에러가 발생하면 루프를 중단하고 로그와 함께 사용자에게 도움을 요청한다.
- **헤더 변경 주의:** `UCLASS`/`USTRUCT`/`UPROPERTY`/`UFUNCTION` 추가·변경이나 새 클래스 추가는 Live Coding으로 반영되지 않을 수 있다. 빌드 성공 후 에디터 재시작이 필요하면 사용자에게 알린다.

---

## 11. 애니메이션 점검: 발 미끄러짐
새 파쿠르 동작을 넣거나 이동 속도·점프 수치를 바꿀 때는 **"발이 땅에 고정된 채 몸만 미끄러지는" 문제를 반드시 점검**하고, 결과를 완료 보고에 포함한다.

- **확인 항목:**
  1. **속도와 모션 보폭:** 이동 속도를 바꾸면 모션 매칭 데이터베이스에 그 속도에 맞는 보폭의 모션이 있는지 확인한다. 없는 속도대에서는 미끄러진다.
  2. **리타깃 모션의 IK 본:** 외부 모션을 리타깃해 넣으면 `ik_foot_l/r`·`ik_hand_*`가 기준 자세로 고정될 수 있다. 발 IK를 쓰는 애님 BP라면 `foot_l/r` 궤적을 IK 본에 구워 넣는다.
  3. **루트 모션 / Motion Warping:** Traversal·파쿠르 동작은 워핑 대상 지점과 실제 장애물 높이·거리가 맞는지 확인한다. 어긋나면 손발이 허공을 짚거나 미끄러진다.
  4. **가산(additive) 모션:** 외부 팩의 대기 모션이 가산 포즈일 수 있다. `additive_anim_type`이 `AAT_NONE`인지 확인한다.
- **측정:** PIE에서 디딤 발 속도와 몸 속도의 비(slip)를 재고, 옆에서 찍은 캡처로 다리가 실제로 움직이는지 확인한다. 측정 스크립트가 필요하면 `Tools/AnimCheck/`에 만든다.

---

## 12. 설계 기본 지침 (아키텍처·성능·안전)
새 코드와 리팩토링 모두 이 지침을 기본값으로 삼는다. 지침을 어겨야 하는 경우(엔진 API 제약 등)는 이유를 주석으로 남기고 설계 요약(1장)에 적는다.

### 12-1. 의존성 규칙
- **방향:** `UI` → `Character`/`Movement`/`Traversal`/`Gameplay`/`World` → `Core` 순으로만 의존한다. 게임플레이 코드는 `UI/` 헤더를 include하지 않는다.
- **통신:** 하위 계층이 상위 계층(UI·연출)에 알릴 때는 델리게이트(`DECLARE_MULTICAST_DELEGATE_*` / `DECLARE_DYNAMIC_MULTICAST_DELEGATE_*`)를 쓴다. 위젯은 스스로 구독하고 `NativeDestruct`에서 해제한다.
- 위젯이 액터를 받아야 하면 `Core/`에 둔 인터페이스로 넘기고, 게임플레이 쪽은 구체 위젯 클래스를 모른다.

### 12-2. 성능·메모리 제약
- **Hot Path 정의:** Tick, `NotifyTick`, 이동 컴포넌트의 물리 갱신(`PhysCustom` 등), 매 프레임 실행되는 파쿠르 판정 트레이스, 반복 타이머(0.5초 이하 주기).
- **Hot Path 안에서 힙 할당·컨테이너 재할당 금지:**
  - 매 호출 쓰는 임시 배열은 멤버 스크래치 버퍼로 두고 `Reset()`으로 재사용한다. 크기는 초기화 시점에 `Reserve()`한다.
  - 크기 상한이 작고 정해진 지역 배열은 `TArray<T, TInlineAllocator<N>>`를 쓴다.
  - `FString::Printf`/`FText::Format` 같은 문자열 생성은 값이 바뀐 경우에만 한다. (디버그 표시 제외)
  - `TArray`를 값으로 반환하는 함수를 Hot Path에서 호출하지 않는다. 순회가 필요하면 `ForEach...(TFunctionRef)` 형태나 const 참조 반환을 쓴다.
- **트레이스 비용:** 매 프레임 판정 트레이스는 개수와 길이를 이름 있는 상수로 제한하고, 필요한 상태(달리는 중, 공중 등)에서만 실행한다. 전용 트레이스 채널을 쓰고 `FCollisionQueryParams`는 재사용한다.
- **연속 메모리:** 순회 대상 데이터는 `TArray<FStruct>`(연속 메모리)로 구성한다. 개별 `UObject`를 만들어 순회하지 않는다.
- **Tick:** 기본 꺼둠(5장). 꼭 필요하면 `bStartWithTickEnabled = false`로 두고 필요한 동안만 `SetComponentTickEnabled`/`SetActorTickEnabled`로 켠다. 짧은 주기 갱신은 타이머를 쓰되 주기는 이름 있는 상수로 둔다.
- **탐색 복잡도:** 탐색은 O(1) 또는 O(log N) 이내로 한다.
  - 컴포넌트·서브시스템은 매번 `FindComponentByClass`/`GetSubsystem`으로 찾지 말고 소유 클래스의 게터나 캐시된 `TWeakObjectPtr`를 쓴다.
  - 특정 종류의 액터 목록(체크포인트 등)은 `TActorIterator`/`GetAllActorsOfClass` 대신 서브시스템에 등록(`Register/Unregister`)해 관리한다.
  - 키 검색이 잦은 컬렉션은 `TMap`/`TSet`을 쓴다. 단, 원소 수 상한이 작은(약 16개 이하) 배열의 선형 검색은 해시보다 빠르므로 허용한다.

### 12-3. 금지 패턴 (Anti-Patterns)
- **원시 포인터로 소유권 관리 금지:** 소유는 `UPROPERTY() TObjectPtr`, 비소유는 `TWeakObjectPtr`, 비 UObject는 `TUniquePtr`/`TSharedPtr`. `new`/`delete` 직접 사용 금지.
- **매직 넘버 하드코딩 금지:** 튜닝 값(점프력, 벽 달리기 시간, 판정 거리 등)은 `UPROPERTY(EditDefaultsOnly)` 또는 DataAsset으로, 고정 상수는 파일 상단 `namespace` 안의 `constexpr`로 이름을 붙인다. (0, 1, 0.5 같은 수학 상수와 `KINDA_SMALL_NUMBER` 류는 예외)
- **존재하지 않는 엔진 API 추측 작성 금지:** 확실하지 않은 API는 엔진 소스(`Engine/Source`, `Engine/Plugins`)나 기존 코드에서 시그니처를 확인한 뒤 쓴다. 확인할 수 없으면 사용자에게 알린다.
- 문자열 `FName`으로 태그·소켓·본을 매번 생성하지 않는다. 태그는 Native Tag(6장), 소켓·본 이름은 `UPROPERTY` 또는 `static const FName`.

### 12-4. 반드시 처리할 엣지 케이스
- **동작 도중 끊김:** 파쿠르 동작(Traversal, 벽 달리기, 매달리기 등) 중 추락·리스폰·다른 동작 진입이 일어나면 이동 모드, 콜리전, 카메라 설정, Motion Warping 대상, 타이머를 모두 원상복구한다.
- **중복 실행 방지:** 같은 입력이 연달아 들어와도 한 번만 처리한다. 진행 중 상태 태그나 플래그로 재진입을 막고, 타이머는 재설정 전에 기존 핸들을 정리한다.
- **Null/Invalid 대상 방어:** 타이머·델리게이트 콜백, 지연 실행 람다는 실행 시점에 대상을 `IsValid()`/`TWeakObjectPtr::Get()`으로 다시 검증한다. 람다는 `CreateWeakLambda`/`CreateUObject`로 묶는다.
- **수명 정리:** `EndPlay`/`NativeDestruct`/`Deinitialize`에서 타이머를 지우고 바인딩한 델리게이트를 해제한다.
