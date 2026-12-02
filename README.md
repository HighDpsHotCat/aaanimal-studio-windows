# AAAnimal Studio — Windows

동물 사진을 로우폴리 3D 모델로 만들고 GLB·STL·STEP·3MF로 저장하는 Windows x64 앱입니다. C17/Win32 화면과 OpenGL 뷰어를 사용하며 AI 추론은 함께 설치되는 Python/PyTorch에서 실행합니다.

## 0.6.0 입체 생성 개선

기본 **입체 우선** 모드는 Python의 TripoSG로 원본 사진에 조건화된 전체 3D 표면을 생성합니다. 주둥이·가슴·몸통의 깊이를 평면적인 앞뒤 깊이 표면으로 다시 덮어쓰지 않습니다. **빠른 생성**은 기존 TripoSR 경로입니다. 현재 창, 참고 사진 수집, 자동 로우폴리, 네 가지 저장 형식을 유지합니다.

입체 우선에는 NVIDIA CUDA GPU가 필요합니다. 첫 사용 시 고정 리비전의 가중치 약 8 GB를 내려받으며 이후 캐시를 재사용합니다. CPU에서는 빠른 생성을 선택하세요. 참고 사진은 기존의 제한된 뒷면 깊이·형상 보완 및 색상에 사용하고, 다른 개체의 머리·다리 합성이 원본 비율을 크게 바꾸면 거부합니다. 사진 밖으로 잘린 발이나 보이지 않는 뒷면은 실측 복원이 아닌 추정입니다.

`volumetric-generation.json`에 실제 모델·리비전·부피를 기록합니다. 생성 원형과 로우폴리 결과를 여섯 방향에서 비교합니다. 색상 경계는 sRGB 사진에서 glTF 선형 색상으로 한 번 변환하여 탈색을 방지합니다. 눈 무늬를 지우는 기존 스타일 정책은 유지합니다.

개발 검증: `python tools/test_volumetric.py`, `native/build.ps1 -Tests`, `python tools/verify_native.py RESULT_DIRECTORY`. CLI 기본도 TripoSG이며 `--backend triposr`로 이전 경로를 선택합니다. 새 설치파일을 만들 때는 추가 Python 의존성이 들어간 runtime을 새로 생성해야 합니다. 이전 0.5.0 runtime ZIP의 재사용만으로는 이 기능이 설치되지 않습니다.

## 설치

[Windows v0.6.0 릴리스](https://github.com/HighDpsHotCat/aaanimal-studio-windows/releases/tag/v0.6.0)에서 **AAAnimalStudio-Setup-0.6.0-x64.exe**를 내려받아 실행하세요.

- Windows 10/11 x64. 관리자 권한, Python, Visual Studio, Blender를 별도로 요구하지 않습니다.
- EXE 하나를 실행하면 v0.6.0의 TripoSG 포함 AI 실행 환경 ZIP 4개를 자동 다운로드하고 SHA-256을 검사한 뒤 설치합니다.
- v0.6.0의 모든 runtime ZIP을 EXE와 같은 폴더에 두면 설치기가 해당 파일들을 재사용합니다. 직접 압축을 풀 필요가 없습니다.
- 설치 및 임시 다운로드 공간을 합쳐 12 GB 이상의 여유 공간을 권장합니다. AI 모델 캐시 공간은 별도로 필요합니다.
- AI 가중치는 첫 기능 실행 때 추가로 다운로드합니다. 기존 사용자 모델 캐시를 재사용합니다.
- NVIDIA GPU용 PyTorch 2.9.1/CUDA 12.8을 포함합니다. 입체 우선은 NVIDIA GPU가 필요하며, CPU에서는 빠른 생성 모드를 사용합니다.
- 설치 위치는 기본적으로 `%LOCALAPPDATA%\Programs\AAAnimal Studio`입니다. 시작 메뉴의 **AAAnimal Studio**로 실행합니다.
- Windows 설정의 설치된 앱에서 제거할 수 있습니다. 생성 결과와 사용자 모델 캐시는 보존합니다.

현재 설치파일에는 Authenticode 서명이 없습니다. Windows가 알 수 없는 게시자 경고를 표시할 수 있습니다. 릴리스의 `SHA256SUMS.txt`로 다운로드한 파일을 확인할 수 있습니다.

## 0.5.1 형상 수정

참고 사진의 몸통이 머리 합성에 섞여 큰 덩어리가 생기던 경우를 수정했습니다. 합성 결과의 여러 방향 윤곽·깊이와 머리·발 비율을 검사하고, 기준을 벗어나면 입력에서 추론한 형상을 보존합니다. 정면 윤곽만 개선하고 옆면을 납작하게 만드는 사진 깊이 보정도 거부합니다. 자동 로우폴리는 귀·머리와 발 영역을 별도로 검사하며 필요한 경우 기존 2,400면 한도 안에서 면 수를 늘립니다. 자세 판별과 설명이 충돌하면 다리 보완을 위한 자세를 확정하지 않습니다. STEP 저장을 막던 매우 작은 내부 역방향 잡면도 제거하며, 겉면의 분리된 발이나 큰 구조는 유지합니다.

기존에 저장한 모델은 자동으로 바뀌지 않습니다. 수정된 앱에서 사진을 다시 생성하세요. 한 장의 사진에서 얻은 원래 AI 추정 자체의 납작함·가려진 구조 오류까지 복원하는 기능은 아닙니다.

## 사용

1. **사진 첨부…** 또는 **예제 사진**으로 사진을 엽니다.
2. 저장 형식과 인쇄 파일의 긴 변(mm)을 정합니다. 기본 저장 형식은 GLB입니다.
3. **3D 생성하기**를 누릅니다. 면 수는 자동으로 결정합니다.
4. 화면 안에서 드래그로 회전하고 휠로 확대합니다. **저장 폴더 열기**로 결과를 확인합니다.

결과는 `문서/AAAnimal Studio/날짜-고유번호`에 저장됩니다. 기존 GLB를 열어 **선택 형식으로 저장**하면 AI를 다시 실행하지 않고 내보냅니다. 입력 사진은 외부 생성 서비스에 업로드하지 않습니다. 종 판별 및 인터넷 참고 사진 검색·다운로드를 수행합니다.

`faceted-form-auto-v3`는 눈 무늬를 제거하고 얼굴과 몸에 각진 면별 법선·색을 적용합니다. 단일 사진의 가려진 부분은 추정이며 실측 형상이나 해부학적 정확성을 보장하지 않습니다. STL은 무색 삼각형, STEP은 평면 삼각형 기반 솔리드이며 원래 CAD 설계 이력을 복원하지 않습니다. 3MF의 색상 지원은 슬라이서·프린터에 따라 다릅니다.

## 개발 및 재빌드

이 저장소는 Windows 전용 소스, AI 어댑터, 설치기와 빌드 스크립트를 관리합니다. [macOS 버전](https://github.com/HighDpsHotCat/aaanimal-studio)은 별도 저장소입니다.

개발에는 Visual Studio C++ Build Tools, Windows x64 Python 3.10, Inno Setup 7.1.1이 필요합니다. C 소스는 C17로 컴파일됩니다.

```powershell
.\setup_ai.cmd
powershell -NoProfile -ExecutionPolicy Bypass -File native\build.ps1 -Tests
.\run.cmd

# 검증된 CUDA 12.8 가상 환경에서 설치 EXE와 runtime ZIP 생성
.\.venv\Scripts\python.exe packaging\build_native_windows.py --iscc "C:\path\to\ISCC.exe"
```

산출물은 `dist/windows-0.6.0/`입니다. 릴리스의 `runtime-manifest.json`은 ZIP별 크기·해시를 기록합니다. 설치 폴더의 `runtime-packages.txt`는 실제 포함된 패키지 버전을 기록합니다. 가상 환경에서 필요한 의존성을 추적해 복사하며 Qt·Blender·사용자 사진·모델 캐시는 포함하지 않습니다. 같은 버전의 runtime ZIP은 `--reuse-runtime`으로 재사용합니다. 이전 0.5.0 ZIP은 TripoSG 의존성이 없어 재사용할 수 없으며 빌드 스크립트가 이를 검사합니다. manifest에는 정확한 다운로드 URL도 기록합니다.

설치 검증은 Inno Setup의 `/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /NOICONS /DIR="테스트경로" /LOG="로그경로"`로 수행할 수 있습니다. 테스트 후 설치 폴더의 `unins000.exe /VERYSILENT /SUPPRESSMSGBOXES /NORESTART`로 제거합니다.

## 출처

[오픈소스·모델·사진의 공식 출처와 사용 목적](docs/THIRD_PARTY.md)을 확인하세요.

TripoSR·BioCLIP·CLIP·BLIP·U²-Net·Depth Anything V2 Small·RTMPose의 사전학습 모델을 사용합니다. 고정 리비전과 소스 라이선스는 [외부 소스 고지](vendor/C-NOTICES.md), `vendor/triposr/LICENSE` 및 각 배포 패키지의 라이선스에 있습니다.

예제 사진: Uoaei1, [Vulpes vulpes Mallnitz 01.jpg](https://commons.wikimedia.org/wiki/File:Vulpes_vulpes_Mallnitz_01.jpg), [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/).

---

## English

**AAAnimal Studio for Windows** turns an animal photo into a low-poly 3D model and exports GLB, STL, STEP, and 3MF. This is the dedicated Windows source repository. The [macOS project](https://github.com/HighDpsHotCat/aaanimal-studio) is maintained separately.

### Install

Download **[AAAnimalStudio-Setup-0.6.0-x64.exe](https://github.com/HighDpsHotCat/aaanimal-studio-windows/releases/download/v0.6.0/AAAnimalStudio-Setup-0.6.0-x64.exe)** from the [v0.6.0 release](https://github.com/HighDpsHotCat/aaanimal-studio-windows/releases/tag/v0.6.0).

- Windows 10/11 x64. **Python, Visual Studio, and Blender are not required for installation.**
- The installer downloads four v0.6.0 runtime ZIPs, including TripoSG dependencies, from this Windows repository and verifies SHA-256 before extraction.
- Alternatively, place all four v0.6.0 runtime ZIPs next to the EXE; the installer reuses them without manual extraction.
- Allow at least 12 GB for installation and temporary downloads, plus additional space for model weights downloaded on first use.
- PyTorch 2.9.1 with CUDA 12.8 is included. The default full-volume TripoSG mode requires an NVIDIA CUDA GPU. Select fast TripoSR generation for CPU execution.
- Launch AAAnimal Studio from the Start menu. Uninstall through Windows Settings. Generated models and model caches are preserved.
- The installer is not code-signed. Windows may display an unknown-publisher warning. Release assets include `SHA256SUMS.txt`.

### Use and limitations

Open a photo or the included example, select export formats and print size, then generate a model. Drag to rotate and use the mouse wheel to zoom. Outputs are saved under `Documents/AAAnimal Studio` in a new folder for each operation. Existing GLB models can be exported without running AI again.

The app uses a native C17/Win32 UI and OpenGL viewer, with neural inference in the bundled Python runtime. Triangle counts are selected automatically. Hidden geometry is estimated, not measured. STEP files contain faceted planar solids, not recovered CAD design history; STL is uncolored, and 3MF color support depends on the slicer and printer.

### Full-volume generation in 0.6.0

Python TripoSG now generates the original-photo 3D surface in the default mode. This surface bypasses the image-depth relief replacement. Fast mode retains TripoSR. Reference anatomy guards, automatic faceted style, and GLB/STL/STEP/3MF exports remain available. Vertex colours cross the Python/native boundary as linear glTF floats to preserve the source coat colour.

### Geometry fixes in 0.5.1

Reference fusion could import part of another animal's torso into its head, creating a large block. Candidates now undergo multiple-view and head/paw proportion checks; unsafe candidates preserve the source reconstruction. Photo-depth corrections that improve the front outline but flatten side geometry are also rejected. Automatic simplification checks the head/ears and feet separately within the existing 2,400-face ceiling. Conflicting pose evidence no longer authorizes standing-leg completion. Tiny enclosed inverted shells that blocked STEP export are cleaned up; external parts and substantial geometry remain intact.

Regenerate the photo to update an existing model. These guards prevent processing-induced distortion; they do not recover missing anatomy or eliminate limitations in the original single-image AI estimate.

### Build from source

Install Visual Studio C++ Build Tools, Windows x64 Python 3.10, and Inno Setup 7.1.1. Run `setup_ai.cmd`, then `powershell -NoProfile -ExecutionPolicy Bypass -File native\build.ps1 -Tests`. Run the app with `run.cmd`.

To build the installer with the tested CUDA environment:

```powershell
.\.venv\Scripts\python.exe packaging\build_native_windows.py --iscc "C:\path\to\ISCC.exe"
```

Output: `dist/windows-0.6.0/`. Build fresh runtime ZIPs for 0.6.0. `--reuse-runtime` only accepts archives whose installed distributions satisfy all current AI requirements; 0.5.0 archives are rejected because they omit TripoSG dependencies. The manifest also records their exact URLs. The installer downloads only from this repository. `runtime-packages.txt` records exact bundled dependency versions.

See [open-source, model, and photo credits](docs/THIRD_PARTY.md) and [source/model notices](vendor/C-NOTICES.md).
