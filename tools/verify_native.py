"""Independent output verification for the C program, never used by the app."""
import json
from pathlib import Path
import struct
import sys

import numpy as np
import trimesh


def check(directory):
    directory = Path(directory)
    report = json.loads((directory / "report.json").read_text(encoding="utf-8"))
    references = json.loads((directory / "references.json").read_text(encoding="utf-8"))
    selected = [r for r in references if r.get("selected")]
    assert len(selected) == report["referenceCount"] and 0 <= len(selected) <= 4
    assert all(r["pageUrl"].startswith(("https://commons.wikimedia.org/", "https://www.inaturalist.org/observations/", "https://www.gbif.org/occurrence/")) for r in selected)
    if 'referenceStatus' in report:
        assert report['referenceStatus'] == ('ready' if len(selected) >= 2 else ('limited' if selected else 'input_only'))
    assert all(r["author"] and r["license"] for r in selected)
    if report.get('learnedVolumetricGeometry'):
        assert report['model'] == 'VAST-AI/TripoSG'
        assert report['revision'] == '2c1c516d22d58db486a058d98d31bb6177344e06'
        generation = json.loads((directory/'volumetric-generation.json').read_text(encoding='utf-8'))
        assert generation['model'] == report['model'] and generation['revision'] == report['revision']
        assert generation['geometryCondition'] == 'original input photo only'
        assert not report['observedSurfaceApplied'] and report['depthModel'] == 'not used'
        assert generation['volumeToBoundingBox'] > 0 and generation['watertight']
    else:
        assert report["model"] == "stabilityai/TripoSR"
        assert report["revision"] == "5b521936b01fbe1890f6f9baed0254ab6351c04a"
    result = {"metadata": report, "meshes": {}}
    automatic = report.get('style') == 'faceted-form-auto-v3'
    if automatic:
        assert report['polygonControl'] == 'automatic'
        assert report['automaticBaseTriangles'] == 900
        assert report['automaticMaxTriangles'] == 2400
        assert 0 < report['resultTriangles'] <= report['automaticMaxTriangles']
        assert report['keptOriginal'] is False
        if 'extremitySilhouetteIoU' in report and not report['styleBudgetLimited']:
            assert report['extremitySilhouetteIoU'] >= .94
            assert report['extremityDepthRMSE'] <= .05
        if report.get('referenceVolumeRejected'):
            assert not report['referenceHeadVolumeApplied'] and not report['referenceLegVolumeApplied']
        if report.get('observedDepthRejected'):
            assert not report['observedSurfaceApplied']
    volume_surface = report.get('style') == 'reference-volume-v5' or report.get('referenceHeadVolumeApplied', False)
    photo_surface = report.get('observedSurfaceApplied', False)
    if volume_surface:
        volume = json.loads((directory / 'volume-completion.json').read_text(encoding='utf-8'))
        assert volume['headApplied'] == report['referenceHeadVolumeApplied'] is True
        assert volume['legsApplied'] == report['referenceLegVolumeApplied']
        assert report['geometryMode'] == 'source_with_anatomy_prior'
        for part in ('head', 'leg'):
            if part == 'leg' and not volume['legsApplied']:
                continue
            index = volume[part+'ReferenceIndex']
            reference = references[index]
            assert reference['volume'+part.title()+'Selected']
            assert reference['author'] and reference['license'] and reference['pageUrl']
            assert volume[part+'Reference']['url'] == reference['url']
        result['volumeCompletion'] = volume
    if photo_surface:
        assert report['observedSurfaceApplied'] is True
        assert report['sourceFrontGeometryPreserved'] is False
        assert report['depthModel'] == 'depth-anything/Depth-Anything-V2-Small-hf'
        assert report['depthRevision'] == '5426e4f0f36572d16453bbda7a8389317b1bef99'
        assert .6 <= report['observedPhotoIoUBefore'] <= 1
        assert report['observedPhotoIoUAfter'] >= report['observedPhotoIoUBefore'] - .01
        assert np.isfinite(report['relativeDepthScale']) and report['relativeDepthScale'] < 0
    if report.get('sourceProportionFit'):
        assert report['sourcePhotoIoUAfterFit'] >= report['sourcePhotoIoUBeforeFit'] + .025
        assert .75 <= report['headHeightScale'] <= 1.73
        assert 0 <= report['separatedLowerLimbBranches'] <= 4
    if report.get('groundPlaneAligned'):
        assert report['separatedLowerLimbBranches'] == 4
        assert 3 <= report['groundTiltDegrees'] <= 40
        assert 0 <= report['footHeightSpreadAfter'] <= report['footHeightSpreadBefore'] * .55
    if "geometryMode" in report:
        completion = json.loads((directory / "shape-completion.json").read_text(encoding="utf-8"))
        shape_selected = [(i, r) for i, r in enumerate(references) if r.get("shapeSelected")]
        assert completion["applied"] == report["shapeReferenceUsed"]
        if not volume_surface:
            assert completion["geometryMode"] == report["geometryMode"]
        assert completion["measuredReconstruction"] is False
        assert completion["colourUsedForSelection"] is False
        if report["shapeReferenceUsed"]:
            assert completion["geometryMode"] in ("reference_body_prior", "source_with_rear_prior")
            assert len(shape_selected) == 1
            index, reference = shape_selected[0]
            assert completion["referenceIndex"] == index
            chosen = [c for c in completion["candidates"] if c["referenceIndex"] == index]
            assert len(chosen) == 1 and chosen[0]["accepted"]
            assert reference["pageUrl"] == chosen[0]["pageUrl"]
            assert reference["author"] and reference["license"] and reference["shapeUse"]
            assert np.isclose(completion["frontSilhouetteIoU"], report["shapeFrontSilhouetteIoU"])
            assert np.isclose(completion["depthRatio"], report["shapeDepthRatio"])
        else:
            assert completion["geometryMode"] == "source_only" and not shape_selected
        result["shapeCompletion"] = completion
    formats = report.get('exportFormats', ['glb'])
    for extension in ('glb', 'stl', 'step', '3mf'):
        assert (directory / ('model.' + extension)).exists() == (extension in formats)
    assert (directory / 'original.glb').exists() == ('glb' in formats)
    if "geometryMode" in report and 'glb' in formats:
        completed = trimesh.load(directory / 'completed.glb', force='mesh')
        assert completed.is_watertight and completed.is_winding_consistent and completed.volume > 0
        result["meshes"]["completed.glb"] = {"triangles": len(completed.faces), "watertight": True, "windingConsistent": True, "volume": float(completed.volume)}
        if report.get('style') == 'observed-smooth-surface-v3':
            original = trimesh.load(directory / 'original.glb', force='mesh', process=False)
            preserved = trimesh.load(directory / 'completed.glb', force='mesh', process=False)
            assert np.array_equal(original.faces, preserved.faces)
            assert np.array_equal(original.vertices[:, :2], preserved.vertices[:, :2])
            middle = original.bounds[:, 2].mean()
            front = original.vertices[:, 2] <= middle
            assert np.array_equal(original.vertices[front], preserved.vertices[front])
            result['sourceGeometryPreserved'] = {'sameTopology': True, 'samePhotoPlaneCoordinates': True, 'sameFrontSurface': True}
        if "faceDetailVertices" in report:
            assert 0 <= report["eyeNoseMouthTriangles"] <= report["faceDetailTriangles"] <= report["resultTriangles"]
            assert 0 <= report["faceReliefMaxDisplacement"] < max(completed.extents) * .06
            assert 0 <= report["creaseMaxDisplacement"] < max(completed.extents) * .007
            budget = report['automaticBaseTriangles'] if automatic else report['requestedTriangles']
            assert report["budgetAdjusted"] == (report["resultTriangles"] > budget)
            if report["faceDetailVertices"]:
                context = json.loads((directory / "input-analysis.json").read_text(encoding="utf-8"))
                assert len(context["faceBox"]) == 4 and report["faceDetailTriangles"] > 0
    glb_meshes = (("original.glb", report["originalTriangles"]), ("model.glb", report["resultTriangles"])) if 'glb' in formats else ()
    for name, count in glb_meshes:
        path = directory / name
        data = path.read_bytes()
        magic, version, length = struct.unpack_from("<III", data)
        assert (magic, version, length) == (0x46546C67, 2, len(data))
        json_length = struct.unpack_from("<I", data, 12)[0]
        document = json.loads(data[20:20 + json_length])
        binary_start = 20 + json_length + 8
        attributes = document["meshes"][0]["primitives"][0]["attributes"]
        accessor = document["accessors"][attributes["COLOR_0"]]
        view = document["bufferViews"][accessor["bufferView"]]
        colors = np.frombuffer(data, dtype="<f4", offset=binary_start + view["byteOffset"], count=accessor["count"] * 4).reshape(-1, 4)
        assert np.isfinite(colors).all() and np.min(colors) >= 0 and np.max(colors) <= 1
        assert np.std(colors[:, :3]) > .01
        normal = document["accessors"][attributes["NORMAL"]]
        view = document["bufferViews"][normal["bufferView"]]
        normals = np.frombuffer(data, dtype="<f4", offset=binary_start + view["byteOffset"], count=normal["count"] * 3).reshape(-1, 3)
        assert np.isfinite(normals).all() and np.allclose(np.linalg.norm(normals, axis=1), 1, atol=1e-4)
        hybrid = name == 'model.glb' and report.get('style') == 'faceted-body-smooth-face-v2'
        faceted = name == "model.glb" and (automatic or report.get("style") == "faceted-c-v1")
        smooth = name == 'model.glb' and report.get('style') in ('observed-smooth-surface-v3', 'photo-depth-surface-v4', 'reference-volume-v5')
        if smooth:
            primitive = document['meshes'][0]['primitives'][0]
            index = document['accessors'][primitive['indices']]
            view = document['bufferViews'][index['bufferView']]
            faces = np.frombuffer(data, dtype='<u4', offset=binary_start + view['byteOffset'], count=index['count']).reshape(-1, 3)
            assert len(normals) < count * 3  # Shared vertices, smooth interpolation.
            assert np.count_nonzero(np.max(abs(normals[faces]-normals[faces[:, :1]]), axis=(1,2)) > 1e-5) > count * .9
            assert np.count_nonzero(np.max(abs(colors[faces]-colors[faces[:, :1]]), axis=(1,2)) > 1e-5) > count * .5
            assert count >= min(report['originalTriangles'], 20000)
        if faceted or hybrid:
            primitive = document["meshes"][0]["primitives"][0]
            index = document["accessors"][primitive["indices"]]
            view = document["bufferViews"][index["bufferView"]]
            assert index["componentType"] == 5125
            faces = np.frombuffer(data, dtype="<u4", offset=binary_start + view["byteOffset"], count=index["count"]).reshape(-1, 3)
            assert len(normals) == count * 3 and len(np.unique(faces)) == count * 3
            if faceted:
                assert np.allclose(normals[faces], normals[faces[:, :1]], atol=1e-6)
                assert np.allclose(colors[faces], colors[faces[:, :1]], atol=1e-6)
            elif report['faceDetailVertices']:
                smooth_faces = np.max(abs(normals[faces]-normals[faces[:, :1]]), axis=(1,2)) > 1e-5
                gradient_faces = np.max(abs(colors[faces]-colors[faces[:, :1]]), axis=(1,2)) > 1e-5
                assert np.count_nonzero(smooth_faces) > 100
                assert np.count_nonzero(gradient_faces) > 100
                assert np.count_nonzero(~smooth_faces) > 50
            position = document["accessors"][attributes["POSITION"]]
            view = document["bufferViews"][position["bufferView"]]
            points = np.frombuffer(data, dtype="<f4", offset=binary_start + view["byteOffset"], count=position["count"] * 3).reshape(-1, 3)
            triangles = points[faces]
            expected = np.cross(triangles[:, 1] - triangles[:, 0], triangles[:, 2] - triangles[:, 0])
            expected /= np.linalg.norm(expected, axis=1, keepdims=True)
            if faceted: assert np.allclose(normals[faces[:, 0]], expected, atol=1e-4)
        mesh = trimesh.load(path, force="mesh")
        assert len(mesh.faces) == count
        assert np.isfinite(mesh.vertices).all()
        # Flat shading intentionally splits normals/colours at every edge.
        # Weld only coincident positions for the geometric topology check.
        if faceted or hybrid:
            mesh.merge_vertices(merge_tex=True, merge_norm=True)
        assert mesh.is_watertight and mesh.is_winding_consistent and mesh.volume > 0
        result["meshes"][name] = {"vertices": len(mesh.vertices), "triangles": len(mesh.faces), "watertight": bool(mesh.is_watertight), "windingConsistent": bool(mesh.is_winding_consistent), "components": len(mesh.split(only_watertight=False)), "volume": float(mesh.volume), "extent": mesh.extents.tolist()}
        if faceted:
            result["meshes"][name].update(flatFaces=True, constantFaceColors=True, exportedVertices=count * 3)
        elif hybrid:
            result['meshes'][name].update(smoothFace=True, continuousFaceColor=True, exportedVertices=count*3)
        elif smooth:
            result['meshes'][name].update(smoothWholeSurface=True, continuousSourceColour=True)
    if automatic:
        assert 0 <= report['minimumSilhouetteIoU'] <= 1
        assert np.isfinite(report['maximumDepthRMSE']) and report['maximumDepthRMSE'] >= 0
        if not report['styleBudgetLimited']:
            assert report['minimumSilhouetteIoU'] >= .94 and report['maximumDepthRMSE'] <= .05
    elif not report["keptOriginal"]:
        assert report["minimumSilhouetteIoU"] >= .94 and report["maximumDepthRMSE"] <= .035
        if report.get('style') in ('observed-smooth-surface-v3', 'photo-depth-surface-v4', 'reference-volume-v5'):
            assert report['minimumSilhouetteIoU'] >= .985 and report['maximumDepthRMSE'] <= .012
    (directory / "verification.json").write_text(json.dumps(result, ensure_ascii=False, indent=2), encoding="utf-8")
    print(json.dumps(result, ensure_ascii=False, indent=2))


if __name__ == "__main__":
    check(sys.argv[1])
