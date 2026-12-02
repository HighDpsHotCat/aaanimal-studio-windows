"""Original-photo TripoSG geometry and visibility-aware colour, in Python.

The GLB boundary uses the app's Y-up, negative-Z source camera convention.
Other individuals are optional anatomical priors, never extra input views.
"""
from pathlib import Path
import json
import struct
import sys
import numpy as np
from PIL import Image

MODEL = ('VAST-AI/TripoSG', 'model', '2c1c516d22d58db486a058d98d31bb6177344e06')
CODE_REVISION = 'e84ec38b624eda6b9194d4b0454ccd2af85bc00a'
FILES = ('model_index.json', 'feature_extractor_dinov2/preprocessor_config.json',
         'image_encoder_dinov2/config.json', 'image_encoder_dinov2/model.safetensors',
         'scheduler/scheduler_config.json', 'transformer/config.json',
         'transformer/diffusion_pytorch_model.safetensors', 'vae/config.json',
         'vae/diffusion_pytorch_model.safetensors')


def foreground(image):
    from scipy import ndimage
    pixels = np.array(image.convert('RGBA'))
    labels, count = ndimage.label(pixels[:, :, 3] > 32)
    if not count:
        raise ValueError('사진에서 동물 영역을 찾지 못했습니다.')
    sizes = np.bincount(labels.ravel())
    sizes[0] = 0
    keep = sizes >= max(12, sizes.max() * .003)
    keep[0] = False
    pixels[:, :, 3] *= keep[labels]
    image = Image.fromarray(pixels)
    box = image.getchannel('A').point(lambda x: 255 if x > 32 else 0).getbbox()
    if box is None:
        raise ValueError('유효한 피사체 영역이 없습니다.')
    return image.crop(box)


def prepare_image(cutout):
    side = round(max(cutout.size) * 1.2)
    image = Image.new('RGB', (side, side), 'white')
    image.paste(cutout, ((side-cutout.width)//2, (side-cutout.height)//2), cutout.getchannel('A'))
    return image


def colour_surface(mesh, cutout):
    """Only visible negative-Z vertices receive detailed source markings.

    A dense vertex depth buffer rejects occluded parts. Coarse coat colour is
    extended around the rear; it never receives eyes/nose/mouth projections.
    This operation does not change a vertex position or mesh connectivity.
    """
    from scipy.ndimage import gaussian_filter, minimum_filter, map_coordinates
    rgba = np.asarray(cutout, dtype=float) / 255
    alpha = rgba[:, :, 3]
    rgb = rgba[:, :, :3]
    h, w = alpha.shape
    p = np.asarray(mesh.vertices)
    low, high = mesh.bounds
    span = np.maximum(high-low, 1e-8)
    u = np.clip((high[0]-p[:, 0])/span[0], 0, 1)
    v = np.clip((high[1]-p[:, 1])/span[1], 0, 1)
    xy = np.array([v*(h-1), u*(w-1)])
    # Exclude dark facial marks and background from the broad rear coat.
    fur = (alpha > .85) & (rgb.mean(axis=2) > .15)
    if not fur.any():
        fur = alpha > .5
    median = np.median(rgb[fur], axis=0) if fur.any() else np.array([.5]*3)
    sigma = max(w, h) * .075
    weights = gaussian_filter(fur.astype(float), sigma)
    coarse = np.stack([gaussian_filter(rgb[:, :, c]*fur, sigma) /
                       np.maximum(weights, 1e-8) for c in range(3)], axis=2)
    coarse[weights < .01] = median
    base = np.stack([map_coordinates(coarse[:, :, c], xy, order=1, mode='nearest') for c in range(3)], axis=1)
    sampled = np.stack([map_coordinates(rgba[:, :, c], xy, order=1, mode='nearest') for c in range(4)], axis=1)
    size = 384
    ix = np.rint(u*(size-1)).astype(int)
    iy = np.rint(v*(size-1)).astype(int)
    depth = np.full((size, size), np.inf)
    np.minimum.at(depth, (iy, ix), p[:, 2])
    depth = minimum_filter(depth, size=3)
    visible = p[:, 2] <= depth[iy, ix] + span.max() * .012
    facing = np.clip((-mesh.vertex_normals[:, 2]-.05)/.65, 0, 1)
    blend = visible * (sampled[:, 3] > .8) * facing
    colours = base*(1-blend[:, None]) + sampled[:, :3]*blend[:, None]
    mesh.visual.vertex_colors = np.column_stack((np.rint(np.clip(colours, 0, 1)*255).astype('uint8'), np.full(len(p), 255, dtype='uint8')))
    return {'visiblePhotoVertices': int((blend > .01).sum()), 'rearColour': 'coarse source coat; no detailed face projection'}


def write_glb(mesh, path):
    """glTF vertex colours are linear floats; photo bytes are sRGB.

    Keeping float colours at this boundary avoids both a washed-out second
    gamma conversion in the native reader and dark 8-bit quantisation.
    """
    colours = np.asarray(mesh.visual.vertex_colors, dtype=np.float32)/255
    colours[:, :3] = np.where(colours[:, :3] <= .04045, colours[:, :3]/12.92,
                             ((colours[:, :3]+.055)/1.055)**2.4)
    arrays = [np.asarray(mesh.vertices, dtype='<f4'), np.asarray(mesh.vertex_normals, dtype='<f4'),
              colours.astype('<f4'), np.asarray(mesh.faces, dtype='<u4')]
    views, accessors, chunks = [], [], []
    offset = 0
    for i, a in enumerate(arrays):
        data = a.tobytes(); chunks.append(data)
        views.append({'buffer': 0, 'byteOffset': offset, 'byteLength': len(data)})
        accessor = {'bufferView': i, 'componentType': 5125 if i == 3 else 5126,
                    'count': a.size if i == 3 else len(a), 'type': 'SCALAR' if i == 3 else ('VEC4' if i == 2 else 'VEC3')}
        if i == 0:
            accessor.update(min=a.min(axis=0).tolist(), max=a.max(axis=0).tolist())
        accessors.append(accessor); offset += len(data)
    doc = {'asset': {'version': '2.0', 'generator': 'AAAnimal Studio Python TripoSG'},
           'scene': 0, 'scenes': [{'nodes': [0]}], 'nodes': [{'mesh': 0}],
           'meshes': [{'primitives': [{'attributes': {'POSITION': 0, 'NORMAL': 1, 'COLOR_0': 2}, 'indices': 3, 'material': 0}]}],
           'materials': [{'pbrMetallicRoughness': {'baseColorFactor': [1, 1, 1, 1], 'metallicFactor': 0, 'roughnessFactor': .85}}],
           'buffers': [{'byteLength': offset}], 'bufferViews': views, 'accessors': accessors}
    header = json.dumps(doc, separators=(',', ':')).encode()
    header += b' ' * (-len(header) % 4)
    binary = b''.join(chunks)
    Path(path).write_bytes(struct.pack('<III', 0x46546c67, 2, 28+len(header)+len(binary)) +
                          struct.pack('<I4s', len(header), b'JSON') + header +
                          struct.pack('<I4s', len(binary), b'BIN\0') + binary)


def infer(args, progress):
    import torch
    import trimesh
    from model_cache import cached_asset
    from ai.triposr_bridge import read_rgba
    if not torch.cuda.is_available():
        raise RuntimeError('입체 우선 모드는 NVIDIA GPU가 필요합니다. 빠른 생성 모드를 선택해 주세요.')
    progress('전체 입체 형상 모델 준비 중 · TripoSG')
    directory = None
    for name in FILES:
        path = cached_asset(MODEL, name, progress)
        if name == 'model_index.json':
            directory = path.parent
    sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'vendor/triposg'))
    from triposg.pipelines.pipeline_triposg import TripoSGPipeline
    torch.set_num_threads(min(torch.get_num_threads(), 6))
    cutout = foreground(read_rgba(args.input))
    try:
        pipe = TripoSGPipeline.from_pretrained(str(directory), torch_dtype=torch.float16,
                                              use_safetensors=True, local_files_only=True).to('cuda')
        pipe.set_progress_bar_config(disable=True)
        def step(pipe, index, timestep, kwargs):
            if index % 5 == 0:
                progress(f'머리·몸통·다리 입체 추론 중 · {index+1}/30')
            if index == 29:
                progress('입체 표면을 추출하는 중')
            return kwargs
        mesh = pipe(image=prepare_image(cutout), generator=torch.Generator('cuda').manual_seed(42),
                    num_inference_steps=30, guidance_scale=7., dense_octree_depth=7,
                    hierarchical_octree_depth=8, callback_on_step_end=step).meshes[0]
    except torch.cuda.OutOfMemoryError as error:
        raise RuntimeError('입체 추론용 GPU 메모리가 부족합니다. 다른 GPU 작업을 닫거나 빠른 생성을 선택해 주세요.') from error
    mesh.update_faces(mesh.nondegenerate_faces())
    mesh.remove_unreferenced_vertices()
    mesh.fix_normals()
    mesh.apply_transform(trimesh.transformations.rotation_matrix(np.pi, [0, 1, 0]))
    if not len(mesh.faces) or not np.isfinite(mesh.vertices).all() or mesh.extents.min() < 1e-6:
        raise ValueError('유효한 입체 표면을 생성하지 못했습니다.')
    progress('입체 표면에 원본 털색을 배치하는 중')
    colour = colour_surface(mesh, cutout)
    report = {'model': MODEL[0], 'revision': MODEL[2], 'codeRevision': CODE_REVISION,
              'seed': 42, 'steps': 30, 'geometryCondition': 'original input photo only',
              'extentsXYZ': mesh.extents.tolist(), 'watertight': bool(mesh.is_watertight),
              'volumeToBoundingBox': abs(float(mesh.volume))/float(np.prod(mesh.extents)),
              'triangles': len(mesh.faces), **colour,
              'meaning': 'pretrained single-image 3D estimate; hidden and cropped anatomy is inferred'}
    write_glb(mesh, args.output)
    args.output.with_name('volumetric-generation.json').write_text(json.dumps(report, ensure_ascii=False, indent=2), encoding='utf-8')
    progress(f'전체 입체 형상 완료 · 삼각형 {len(mesh.faces):,}개')
