#include "fauna.h"
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <io.h>
#include <fcntl.h>

static HANDLE cancel_event;
static BOOL WINAPI interrupt(DWORD event){if(event==CTRL_C_EVENT||event==CTRL_BREAK_EVENT){SetEvent(cancel_event);return TRUE;}return FALSE;}
static void progress(void *context,const wchar_t *message){(void)context;wprintf(L"%s\n",message);fflush(stdout);}
static int absolute(const wchar_t *path,wchar_t *out){DWORD n=GetFullPathNameW(path,FS_PATH,out,NULL);return n>0&&n<FS_PATH;}
static unsigned formats_arg(const wchar_t *value){
    wchar_t copy[64],*state=NULL;if(wcslen(value)>=64)return 0;wcscpy_s(copy,64,value);unsigned formats=0;
    for(wchar_t *part=wcstok_s(copy,L",",&state);part;part=wcstok_s(NULL,L",",&state)){
        if(!_wcsicmp(part,L"glb"))formats|=EXPORT_GLB;else if(!_wcsicmp(part,L"stl"))formats|=EXPORT_STL;else if(!_wcsicmp(part,L"step"))formats|=EXPORT_STEP;else if(!_wcsicmp(part,L"3mf"))formats|=EXPORT_3MF;else return 0;
    }return formats;
}
int wmain(int argc,wchar_t **argv){
    _setmode(_fileno(stdout),_O_U8TEXT);_setmode(_fileno(stderr),_O_U8TEXT);
    if((argc==4||argc==6)&&(!wcscmp(argv[1],L"--export-stl")||!wcscmp(argv[1],L"--export-step")||!wcscmp(argv[1],L"--export-3mf"))){
        double mm=100;wchar_t *end=NULL,error[FS_ERROR]={0};Mesh mesh={0};
        if(argc==6){if(wcscmp(argv[4],L"--size-mm"))goto usage;mm=wcstod(argv[5],&end);if(!end||*end||end==argv[5])goto usage;}
        if(GetFileAttributesW(argv[3])!=INVALID_FILE_ATTRIBUTES){fwprintf(stderr,L"출력 파일이 이미 있습니다.\n");return 1;}
        int ok=mesh_read_glb(argv[2],&mesh,error);
        if(ok)ok=!wcscmp(argv[1],L"--export-stl")?mesh_write_stl(argv[3],&mesh,mm,NULL,error):(!wcscmp(argv[1],L"--export-step")?mesh_write_step(argv[3],&mesh,mm,NULL,error):mesh_write_3mf(argv[3],&mesh,mm,NULL,error));
        mesh_free(&mesh);if(!ok){fwprintf(stderr,L"%s\n",error);return 1;}wprintf(L"Saved: %s\n",argv[3]);return 0;
    }
    if(argc>=3&&!wcscmp(argv[1],L"--inspect")){
        Mesh m={0};wchar_t error[FS_ERROR]={0};if(!mesh_read_glb(argv[2],&m,error)){fwprintf(stderr,L"%s\n",error);return 1;}
        wprintf(L"vertices=%u triangles=%u\n",m.vertex_count,m.triangle_count);mesh_free(&m);return 0;
    }
    if(argc==6&&(!wcscmp(argv[1],L"--simplify")||!wcscmp(argv[1],L"--lowpoly")||!wcscmp(argv[1],L"--surface"))){
        Mesh a={0},b={0};wchar_t error[FS_ERROR]={0};uint32_t target=(uint32_t)_wtoi(argv[4]);
        int faceted=!wcscmp(argv[1],L"--lowpoly"),kept=0;Quality q={0};
        if(wcscmp(argv[3],L"--target")||target<300||target>200000||!mesh_read_glb(argv[2],&a,error))goto failed;
        if(!wcscmp(argv[1],L"--surface")){if(!mesh_surface(&a,&b,target,NULL,&q,&kept,error))goto failed;}
        else if(faceted){if(!mesh_lowpoly(&a,&b,target,NULL,&q,&kept,error))goto failed;}
        else{if(!mesh_copy(&a,&b)||!mesh_simplify(&b,target,NULL,error))goto failed;q=mesh_compare(&a,&b);}
        wprintf(L"triangles=%u -> %u, minimum IoU=%.6f, depth RMSE=%.6f\n",a.triangle_count,b.triangle_count,q.silhouette_iou,q.depth_rmse);
        if(GetFileAttributesW(argv[5])!=INVALID_FILE_ATTRIBUTES){fs_error(error,L"출력 파일이 이미 있습니다.");goto failed;}
        char metadata[512];snprintf(metadata,sizeof(metadata),"{\"tool\":\"C lowpoly processor\",\"style\":\"%s\",\"requestedTriangles\":%u,\"resultTriangles\":%u,\"minimumSilhouetteIoU\":%.9g,\"maximumDepthRMSE\":%.9g}",faceted?"faceted-c-v1":"smooth",target,b.triangle_count,q.silhouette_iou,q.depth_rmse);
        if(!mesh_write_glb(argv[5],&b,metadata,error))goto failed;
        mesh_free(&a);mesh_free(&b);return 0;
failed:fwprintf(stderr,L"%s\n",error);mesh_free(&a);mesh_free(&b);return 1;
    }
    if(argc==8&&!wcscmp(argv[1],L"--form")){
        Job j={0};Mesh source={0},out={0};Photo photo={0};j.progress=progress;
        if(wcscmp(argv[3],L"--context")||wcscmp(argv[5],L"--photo"))goto usage;
        int ok=GetFileAttributesW(argv[7])==INVALID_FILE_ATTRIBUTES&&mesh_read_glb(argv[2],&source,j.error)&&photo_read(argv[6],&photo,j.error)&&mesh_form_model(&j,argv[4],&photo,&source,&out);
        if(ok){char meta[512];snprintf(meta,sizeof(meta),"{\"polygonControl\":\"automatic\",\"style\":\"faceted-form-auto-v3\",\"eyeRegionsSuppressed\":%d,\"uniformCoatFallback\":%s,\"automaticBaseTriangles\":%u,\"resultTriangles\":%u,\"automaticMaxTriangles\":%u,\"styleBudgetLimited\":%s,\"minimumSilhouetteIoU\":%.9g,\"maximumDepthRMSE\":%.9g}",j.eye_regions,j.eye_colour_fallback?"true":"false",j.target,out.triangle_count,FS_FORM_MAX_TRIANGLES,j.style_budget_limited?"true":"false",j.quality.silhouette_iou,j.quality.depth_rmse);ok=mesh_write_glb(argv[7],&out,meta,j.error);}
        if(ok)wprintf(L"triangles=%u -> %u, IoU=%.6f, RMSE=%.6f, eye regions=%d, colour fallback=%d\n",source.triangle_count,out.triangle_count,j.quality.silhouette_iou,j.quality.depth_rmse,j.eye_regions,j.eye_colour_fallback);
        else fwprintf(stderr,L"%s\n",j.error[0]?j.error:L"출력 파일이 이미 있거나 입력이 잘못되었습니다.");
        mesh_free(&source);mesh_free(&out);photo_free(&photo);return ok?0:1;
    }
    Job job={0};job.target=FS_FORM_BASE_TRIANGLES;job.resolution=320;job.progress=progress;job.formats=EXPORT_GLB;job.cad_size_mm=100;job.volumetric=1;
    if(!fs_root(job.root)){fwprintf(stderr,L"프로젝트 루트를 찾지 못했습니다.\n");return 1;}
    for(int i=1;i<argc;i++){
        if(!wcscmp(argv[i],L"--generate"))continue;
        if(!wcscmp(argv[i],L"--no-shape")){job.shape_disabled=1;continue;}
        if(i+1>=argc)goto usage;
        if(!wcscmp(argv[i],L"--backend")){const wchar_t *backend=argv[++i];if(wcscmp(backend,L"triposg")&&wcscmp(backend,L"triposr"))goto usage;job.volumetric=!wcscmp(backend,L"triposg");}
        else if(!wcscmp(argv[i],L"--input")){if(!absolute(argv[++i],job.input))goto usage;}
        else if(!wcscmp(argv[i],L"--output")){if(!absolute(argv[++i],job.output))goto usage;}
        else if(!wcscmp(argv[i],L"--formats")){job.formats=formats_arg(argv[++i]);if(!job.formats)goto usage;}
        else if(!wcscmp(argv[i],L"--size-mm")){wchar_t *end=NULL;job.cad_size_mm=wcstod(argv[++i],&end);if(!end||*end||end==argv[i])goto usage;}
        else if(!wcscmp(argv[i],L"--resolution"))job.resolution=(uint32_t)_wtoi(argv[++i]);else goto usage;
    }
    if(!job.input[0])goto usage;
    cancel_event=job.cancel=CreateEventW(NULL,TRUE,FALSE,NULL);if(!cancel_event)return 1;SetConsoleCtrlHandler(interrupt,TRUE);
    int ok=fs_generate(&job);mesh_free(&job.preview);SetConsoleCtrlHandler(interrupt,FALSE);CloseHandle(cancel_event);
    if(!ok){fwprintf(stderr,L"%s\n",job.error);return 1;}wprintf(L"Saved: %s\n",job.result);return 0;
usage:
    wprintf(L"Geometry backend: --backend triposg (default, NVIDIA GPU) or --backend triposr (CPU/GPU).\n");
    wprintf(L"fauna-cli --form model.glb --context RESULT_DIRECTORY --photo cutout.rgba NEW_OUTPUT.glb\n");
    wprintf(L"fauna-cli --generate --input photo.jpg [--output NEW_DIRECTORY] [--resolution 320] [--formats glb,stl,step,3mf] [--size-mm 100]\nfauna-cli --export-stl model.glb NEW_OUTPUT.stl [--size-mm 100]\nfauna-cli --export-step model.glb NEW_OUTPUT.step [--size-mm 100]\nfauna-cli --export-3mf model.glb NEW_OUTPUT.3mf [--size-mm 100]\nfauna-cli --inspect model.glb\nfauna-cli --surface model.glb --target 20000 NEW_OUTPUT.glb\nfauna-cli --lowpoly model.glb --target 1200 NEW_OUTPUT.glb\nfauna-cli --simplify model.glb --target 2400 NEW_OUTPUT.glb\n");return 2;
}
