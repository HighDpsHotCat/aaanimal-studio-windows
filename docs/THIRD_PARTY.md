## 오픈소스 및 모델 출처 / Open-Source and Model Credits

이 릴리스에서 사용하는 주요 프로젝트와 원 출처입니다. 모델 가중치는 첫 사용 시 내려받으며, 각 프로젝트·모델·데이터의 저작권과 라이선스는 해당 출처에 있습니다.

The following are the main projects used by this release and their original sources. Model weights are downloaded on first use. Copyright and license notices for each project, model, and dataset are available at the linked sources.

### AI 모델 / AI Models

| 프로젝트 / Project | 용도 / Use | 원 출처 / Original Source |
| --- | --- | --- |
| TripoSG / DINOv2 | 입체 우선 모드의 전체 3D 표면 / Full volumetric surface | [Source](https://github.com/VAST-AI-Research/TripoSG/tree/e84ec38b624eda6b9194d4b0454ccd2af85bc00a) · [Model](https://huggingface.co/VAST-AI/TripoSG) · `vendor/triposg/LICENSE`, `NOTICE`, `FAUNA_CHANGES.txt` |
| TripoSR | 사진 한 장의 3D 형상 추론 / Single-image 3D reconstruction | [Source](https://github.com/VAST-AI-Research/TripoSR) · [Model weights](https://huggingface.co/stabilityai/TripoSR) |
| DINO ViT-B/16 | TripoSR 이미지 인코더 구성 / Image-encoder configuration used by TripoSR | [Source](https://github.com/facebookresearch/dino) · [Model/configuration](https://huggingface.co/facebook/dino-vitb16) |
| BioCLIP / TreeOfLife-10M | 동물 종 판별 / Animal species identification | [Source](https://github.com/Imageomics/bioclip) · [Model](https://huggingface.co/imageomics/bioclip) · [Dataset and embeddings](https://huggingface.co/datasets/imageomics/TreeOfLife-10M) |
| OpenAI CLIP ViT-B/32 | 사진의 자세·방향·내용 분석 / Visual cues for posture, viewpoint, and content | [Source](https://github.com/openai/CLIP) · [Model](https://huggingface.co/openai/clip-vit-base-patch32) |
| BLIP | 사진 설명을 통한 자세 분석 보조 / Image captions supporting posture analysis | [Source](https://github.com/salesforce/BLIP) · [Model](https://huggingface.co/Salesforce/blip-image-captioning-base) |
| U²-Net / rembg | 배경 분리 / Background removal | [U²-Net](https://github.com/xuebinqin/U-2-Net) · [rembg](https://github.com/danielgatis/rembg) |
| Depth Anything V2 Small | 단일 사진의 상대 깊이 추정 / Relative depth estimation from a single image | [Source](https://github.com/DepthAnything/Depth-Anything-V2) · [Model](https://huggingface.co/depth-anything/Depth-Anything-V2-Small-hf) |
| RTMPose-m AP-10K / MMPose | 동물의 눈·코·관절 2D 위치 추정 / Animal landmark and joint estimation | [MMPose source](https://github.com/open-mmlab/mmpose) · [RTMPose project](https://github.com/open-mmlab/mmpose/tree/main/projects/rtmpose) |

### 주요 라이브러리 / Main Libraries

| 프로젝트 / Project | 용도 / Use |
| --- | --- |
| [CPython](https://github.com/python/cpython) | 함께 배포하는 Python 실행 환경 / Bundled Python runtime |
| [PyTorch](https://github.com/pytorch/pytorch) · [TorchVision](https://github.com/pytorch/vision) | 신경망 추론 및 이미지 처리 / Neural inference and image processing |
| [Transformers](https://github.com/huggingface/transformers) · [Hugging Face Hub](https://github.com/huggingface/huggingface_hub) | 모델 실행·다운로드·캐시 / Model execution, download, and caching |
| [OpenCLIP](https://github.com/mlfoundations/open_clip) · [timm](https://github.com/huggingface/pytorch-image-models) | BioCLIP 및 비전 모델 지원 / BioCLIP and vision-model support |
| [ONNX Runtime](https://onnxruntime.ai/) | U²-Net·RTMPose ONNX 추론 / ONNX inference for U²-Net and RTMPose |
| [NumPy](https://github.com/numpy/numpy) · [SciPy](https://github.com/scipy/scipy) | 수치·배열 처리 / Numerical and array operations |
| [scikit-image](https://github.com/scikit-image/scikit-image) · [Trimesh](https://github.com/mikedh/trimesh) | TripoSR 표면 추출과 메시 처리 / TripoSR surface extraction and mesh handling |
| [OpenCV](https://github.com/opencv/opencv) | 이미지 전처리 및 고양이 얼굴 검출 / Image preprocessing and cat-face detection |
| [Pillow](https://github.com/python-pillow/Pillow) · [ImageIO](https://github.com/imageio/imageio) | 이미지 읽기·변환 / Image I/O and conversion |
| [PyMatting](https://github.com/pymatting/pymatting) | rembg의 매팅 의존성 / Matting dependency used by rembg |
| [Numba](https://github.com/numba/numba) · [llvmlite](https://github.com/numba/llvmlite) | 이미지 처리 의존성의 수치 연산 가속 / Numerical acceleration for image-processing dependencies |
| [OmegaConf](https://github.com/omry/omegaconf) · [einops](https://github.com/arogozhnikov/einops) | 모델 구성과 텐서 연산 / Model configuration and tensor operations |
| [pandas](https://github.com/pandas-dev/pandas) | BioCLIP 의존성의 데이터 처리 / Data handling in BioCLIP dependencies |
| [cgltf](https://github.com/jkuhlmann/cgltf) | C에서 GLB/glTF 읽기 / GLB/glTF loading in C |
| [cJSON](https://github.com/DaveGamble/cJSON) | C에서 JSON 읽기·쓰기 / JSON parsing and writing in C |

### 설치 도구 / Installer Tools

- **[Inno Setup](https://github.com/jrsoftware/issrc)** — Windows 설치·제거 프로그램 제작 / Windows installer and uninstaller creation.
- **[7-Zip](https://github.com/ip7z/7zip)** — Inno Setup에 포함된 압축 해제 구성요소 / Archive extraction component used by Inno Setup.

고정 소스 버전·모델 리비전과 라이선스 고지는 **[C-NOTICES.md](https://github.com/HighDpsHotCat/aaanimal-studio-windows/blob/v0.5.0/vendor/C-NOTICES.md)**, 직접 AI 의존성은 **[ai/requirements.txt](https://github.com/HighDpsHotCat/aaanimal-studio-windows/blob/v0.5.0/ai/requirements.txt)**에 기록되어 있습니다. 간접 의존성을 포함한 실제 패키지 버전 목록은 설치 폴더의 `runtime-packages.txt`에서 확인할 수 있습니다. 배포 패키지에 포함된 라이선스·저작권 고지를 유지했습니다.

Pinned source versions, model revisions, and notices are documented in **[C-NOTICES.md](https://github.com/HighDpsHotCat/aaanimal-studio-windows/blob/v0.5.0/vendor/C-NOTICES.md)**. Direct AI dependencies are listed in **[ai/requirements.txt](https://github.com/HighDpsHotCat/aaanimal-studio-windows/blob/v0.5.0/ai/requirements.txt)**. Exact bundled package versions, including transitive dependencies, are listed in `runtime-packages.txt` in the installation directory. Bundled packages retain the license and copyright notices provided in their distributions.

### 사진·분류 정보 출처 / Photo and Taxonomy Sources

- [Wikidata](https://www.wikidata.org/) — 학명과 별칭 / Scientific names and aliases.
- [Wikimedia Commons](https://commons.wikimedia.org/), [iNaturalist](https://www.inaturalist.org/), [GBIF](https://techdocs.gbif.org/en/openapi/images) — 참고 사진·관찰 정보 / Reference photos and observation records.
- 예제 사진 / Sample photo: **Uoaei1**, [Vulpes vulpes Mallnitz 01.jpg](https://commons.wikimedia.org/wiki/File:Vulpes_vulpes_Mallnitz_01.jpg), [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/).

참고 사진마다 원본 URL·저작자·라이선스는 생성 결과 폴더의 `references.json`에 기록됩니다.

Original URLs, authors, and licenses for reference photos are recorded in `references.json` in each generation's output folder.
