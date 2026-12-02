"""Run using INSTALL_DIR/runtime/python.exe to verify an isolated installation."""
import importlib
import json
from pathlib import Path
import subprocess
import sys

root = Path(sys.executable).resolve().parents[1]
assert sys.flags.isolated, "Installed Python must ignore environment/user packages"
assert Path(sys.prefix).resolve() == root / "runtime", sys.prefix
assert all(not path or Path(path).resolve().is_relative_to(root) for path in sys.path), sys.path
for name in ("numpy", "PIL", "torch", "torchvision", "transformers", "huggingface_hub",
             "omegaconf", "einops", "trimesh", "skimage", "rembg", "cv2", "onnxruntime",
             "open_clip", "bioclip", "scipy", "numba", "classifier", "photo_context",
             "ai.animal_pose", "ai.triposr_bridge"):
    module = importlib.import_module(name)
    assert Path(module.__file__).resolve().is_relative_to(root), (name, module.__file__)
import torch
device = "cuda" if torch.cuda.is_available() else "cpu"
assert torch.arange(10, device=device).sum().item() == 45
subprocess.run([sys.executable, "-X", "utf8", str(root / "ai/triposr_bridge.py"), "--help"], check=True)
print(json.dumps({"runtime": str(root), "torch": torch.__version__, "device": device,
                  "gpu": torch.cuda.get_device_name() if device == "cuda" else None,
                  "isolated": bool(sys.flags.isolated), "imports": "passed"}, ensure_ascii=False))
