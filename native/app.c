#include "fauna.h"
#include <windowsx.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shlwapi.h>
#include <process.h>
#include <stdlib.h>
#include <wchar.h>
#include <math.h>

enum{PHOTO=101,GENERATE,CANCEL,QUALITY=105,OPEN,FOLDER,EXAMPLE,GLB,STL,STEP,CADSIZE,SAVE,SHAPE,THREEMF,QUALITY_HELP,FORMAT_HELP};
#define PROGRESS_MESSAGE (WM_APP+1)
#define COMPLETE_MESSAGE (WM_APP+2)
typedef struct {
    HWND window,viewport,choose,generate,cancel,style,quality,open,folder,example,filename,status,bar,info,save;
    HWND labels[7],formats[4],cad_size,shape,quality_help,format_help;HFONT font,title,heading;HBRUSH background,white;HANDLE worker;int busy,closing,saving;
    wchar_t photo_path[FS_PATH],folder_path[FS_PATH];Photo photo;Mesh mesh;Job job;
} App;
static App app;
static HWND control(App *a,const wchar_t *cls,const wchar_t *text,DWORD style,int id){
    HWND w=CreateWindowExW(0,cls,text,WS_CHILD|WS_VISIBLE|style,0,0,10,10,a->window,(HMENU)(INT_PTR)id,GetModuleHandleW(NULL),NULL);
    SendMessageW(w,WM_SETFONT,(WPARAM)a->font,TRUE);return w;
}
static void layout(App *a){
    RECT r;GetClientRect(a->window,&r);int left=28,width=290,vx=344,vw=r.right-vx-24;
    MoveWindow(a->labels[0],left,91,width,24,TRUE);MoveWindow(a->choose,left,294,width,34,TRUE);
    MoveWindow(a->filename,left,334,width,23,TRUE);MoveWindow(a->labels[1],left,368,width-38,24,TRUE);
    MoveWindow(a->style,left,404,135,26,TRUE);MoveWindow(a->quality,left+145,398,145,180,TRUE);
    MoveWindow(a->quality_help,left+262,366,28,28,TRUE);MoveWindow(a->shape,left,443,width,24,TRUE);
    MoveWindow(a->labels[4],left,482,width-38,24,TRUE);
    MoveWindow(a->format_help,left+262,480,28,28,TRUE);
    for(int i=0;i<4;i++)MoveWindow(a->formats[i],left+i*73,516,72,27,TRUE);
    MoveWindow(a->labels[5],left,558,212,26,TRUE);MoveWindow(a->cad_size,left+216,555,74,28,TRUE);
    MoveWindow(a->generate,left,593,width,40,TRUE);MoveWindow(a->cancel,left,641,width,28,TRUE);MoveWindow(a->bar,left,679,width,5,TRUE);
    MoveWindow(a->status,left,697,width,64,TRUE);MoveWindow(a->folder,left,r.bottom-50,width,32,TRUE);
    MoveWindow(a->labels[3],vx,91,180,25,TRUE);MoveWindow(a->open,r.right-154,86,130,32,TRUE);
    MoveWindow(a->save,r.right-350,86,186,32,TRUE);
    MoveWindow(a->viewport,vx,130,vw,r.bottom-203,TRUE);MoveWindow(a->info,vx,r.bottom-61,vw,38,TRUE);
    MoveWindow(a->example,183,88,135,28,TRUE);
}
static void busy(App *a,int state){
    a->busy=state;EnableWindow(a->choose,!state);EnableWindow(a->example,!state);EnableWindow(a->quality,!state);EnableWindow(a->open,!state);
    EnableWindow(a->shape,!state);
    EnableWindow(a->generate,!state&&a->photo_path[0]);EnableWindow(a->cancel,state);SendMessage(a->bar,PBM_SETMARQUEE,state,40);ShowWindow(a->bar,state?SW_SHOW:SW_HIDE);
    EnableWindow(a->save,!state&&a->mesh.triangle_count);EnableWindow(a->folder,!state&&a->folder_path[0]);
    for(int i=0;i<4;i++)EnableWindow(a->formats[i],!state);
    EnableWindow(a->cad_size,!state&&(SendMessage(a->formats[1],BM_GETCHECK,0,0)==BST_CHECKED||SendMessage(a->formats[2],BM_GETCHECK,0,0)==BST_CHECKED||SendMessage(a->formats[3],BM_GETCHECK,0,0)==BST_CHECKED));
}
static void show_model(App *a,Mesh *mesh){
    viewer_mesh(a->viewport,NULL);mesh_free(&a->mesh);a->mesh=*mesh;memset(mesh,0,sizeof(*mesh));viewer_mesh(a->viewport,&a->mesh);
    wchar_t info[256];swprintf_s(info,256,L"삼각형 %u개",a->mesh.triangle_count);SetWindowTextW(a->info,info);
    EnableWindow(a->save,!a->busy&&a->mesh.triangle_count);
}
static void load_model(App *a,const wchar_t *path){
    Mesh mesh={0};wchar_t error[FS_ERROR]={0};if(!mesh_read_glb(path,&mesh,error)){MessageBoxW(a->window,error,L"3D 파일 열기",MB_OK|MB_ICONERROR);return;}
    show_model(a,&mesh);
    DWORD length=GetFullPathNameW(path,FS_PATH,a->folder_path,NULL);if(!length||length>=FS_PATH)a->folder_path[0]=0;else PathRemoveFileSpecW(a->folder_path);
    EnableWindow(a->folder,a->folder_path[0]!=0);
    SetWindowTextW(a->status,L"모델 불러오기 완료");
}
static void load_photo(App *a,const wchar_t *path){
    if(a->busy)return;Photo p={0};wchar_t error[FS_ERROR]={0};
    if(!photo_load(path,&p,error)){MessageBoxW(a->window,error,L"사진 열기",MB_OK|MB_ICONERROR);return;}
    photo_free(&a->photo);a->photo=p;wcscpy_s(a->photo_path,FS_PATH,path);SetWindowTextW(a->filename,PathFindFileNameW(path));SetWindowTextW(a->status,L"사진 준비 완료\n생성 버튼을 눌러 시작하세요.");busy(a,0);InvalidateRect(a->window,NULL,FALSE);
}
static void browse(App *a,int model){
    wchar_t path[FS_PATH]={0};OPENFILENAMEW o={0};o.lStructSize=sizeof(o);o.hwndOwner=a->window;o.lpstrFile=path;o.nMaxFile=FS_PATH;
    o.lpstrFilter=model?L"정점 색상 GLB\0*.glb\0\0":L"사진 (JPG, PNG, WEBP)\0*.jpg;*.jpeg;*.png;*.webp\0\0";o.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR;
    if(GetOpenFileNameW(&o)){if(model)load_model(a,path);else load_photo(a,path);}
}
static void progress(void *context,const wchar_t *message){
    App *a=context;wchar_t *copy=_wcsdup(message);if(copy&&!PostMessageW(a->window,PROGRESS_MESSAGE,0,(LPARAM)copy))free(copy);
}
static unsigned __stdcall worker(void *context){App *a=context;int ok=a->saving?fs_save_model(&a->job,&a->job.preview):fs_generate(&a->job);PostMessageW(a->window,COMPLETE_MESSAGE,ok,0);return 0;}
static void generate(App *a,int saving){
    if(saving&&!a->mesh.triangle_count)return;
    BOOL valid=FALSE;
    unsigned formats=0;for(int i=0;i<4;i++)if(SendMessage(a->formats[i],BM_GETCHECK,0,0)==BST_CHECKED)formats|=1u<<i;
    if(!formats){MessageBoxW(a->window,L"저장할 형식을 하나 이상 선택하세요.",L"저장 형식",MB_OK);return;}
    UINT mm=GetDlgItemInt(a->window,CADSIZE,&valid,FALSE);
    if((formats&(EXPORT_STL|EXPORT_STEP|EXPORT_3MF))&&(!valid||mm<1||mm>10000)){MessageBoxW(a->window,L"인쇄 파일 크기를 1~10,000 mm 사이로 입력하세요.",L"모델 크기",MB_OK);return;}
    mesh_free(&a->job.preview);
    memset(&a->job,0,sizeof(a->job));
    if(saving){if(!mesh_copy(&a->mesh,&a->job.preview)){MessageBoxW(a->window,L"모델 복사 메모리가 부족합니다.",L"모델 저장",MB_OK);return;}}
    else if(!fs_root(a->job.root)){MessageBoxW(a->window,L"프로젝트 폴더에서 run.cmd로 실행하세요.",L"실행 위치",MB_OK);return;}
    a->saving=saving;a->job.formats=formats;a->job.cad_size_mm=mm;
    a->job.shape_disabled=SendMessage(a->shape,BM_GETCHECK,0,0)!=BST_CHECKED;
    wcscpy_s(a->job.input,FS_PATH,a->photo_path);a->job.target=FS_FORM_BASE_TRIANGLES;a->job.volumetric=SendMessageW(a->quality,CB_GETCURSEL,0,0)==1;a->job.resolution=a->job.volumetric?320:256;
    a->job.cancel=CreateEventW(NULL,TRUE,FALSE,NULL);a->job.context=a;a->job.progress=progress;
    if(!a->job.cancel){mesh_free(&a->job.preview);return;}busy(a,1);SetWindowTextW(a->status,saving?L"현재 모델 저장을 준비하는 중":L"생성을 준비하는 중");
    a->worker=(HANDLE)_beginthreadex(NULL,0,worker,a,0,NULL);
    if(!a->worker){CloseHandle(a->job.cancel);a->job.cancel=NULL;mesh_free(&a->job.preview);busy(a,0);SetWindowTextW(a->status,L"작업 스레드를 시작하지 못했습니다.");}
}
static void paint(App *a,HDC dc){
    RECT bounds;GetClientRect(a->window,&bounds);FillRect(dc,&bounds,a->background);RECT mast={0,0,bounds.right,68};FillRect(dc,&mast,(HBRUSH)GetStockObject(BLACK_BRUSH));
    SetBkMode(dc,TRANSPARENT);SetTextColor(dc,RGB(255,255,255));SelectObject(dc,a->title);const wchar_t *brand=L"AAAnimal Studio";TextOutW(dc,28,15,brand,(int)wcslen(brand));
    SelectObject(dc,a->font);SetTextColor(dc,RGB(195,195,195));const wchar_t *sub=L"사진 → 3D";TextOutW(dc,306,27,sub,(int)wcslen(sub));
    RECT frame={28,124,318,282};FillRect(dc,&frame,a->white);
    if(a->photo.rgba){
        Photo *p=&a->photo;size_t n=(size_t)p->width*p->height;unsigned char *bgra=malloc(n*4);
        if(bgra){for(size_t i=0;i<n;i++){const unsigned char *s=p->rgba+i*4;for(int k=0;k<3;k++)bgra[i*4+k]=(unsigned char)((s[2-k]*s[3]+245*(255-s[3]))/255);bgra[i*4+3]=255;}
            double factor=fmin(290./p->width,158./p->height);int w=(int)(p->width*factor),h=(int)(p->height*factor);BITMAPINFO info={0};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);info.bmiHeader.biWidth=p->width;info.bmiHeader.biHeight=-(LONG)p->height;info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;info.bmiHeader.biCompression=BI_RGB;
            SetStretchBltMode(dc,HALFTONE);StretchDIBits(dc,28+(290-w)/2,124+(158-h)/2,w,h,0,0,p->width,p->height,bgra,&info,DIB_RGB_COLORS,SRCCOPY);free(bgra);}
    }else{SetTextColor(dc,RGB(120,120,120));DrawTextW(dc,L"사진을 첨부하거나\n이곳에 끌어 놓으세요",-1,&frame,DT_CENTER|DT_VCENTER|DT_WORDBREAK);}
}
static LRESULT CALLBACK procedure(HWND w,UINT msg,WPARAM wp,LPARAM lp){
    App *a=&app;
    switch(msg){
    case WM_CREATE:{
        a->window=w;a->background=CreateSolidBrush(RGB(245,245,245));a->white=CreateSolidBrush(RGB(255,255,255));
        a->font=CreateFontW(-15,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Malgun Gothic");
        a->title=CreateFontW(-29,0,0,0,FW_BOLD,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
        a->heading=CreateFontW(-18,0,0,0,FW_BOLD,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Malgun Gothic");
        a->labels[0]=control(a,L"STATIC",L"사진 입력",0,0);a->labels[1]=control(a,L"STATIC",L"모델 스타일 / 품질",0,0);
        a->labels[3]=control(a,L"STATIC",L"3D 미리 보기",0,0);
        a->quality_help=control(a,L"BUTTON",L"?",WS_TABSTOP,QUALITY_HELP);a->format_help=control(a,L"BUTTON",L"?",WS_TABSTOP,FORMAT_HELP);
        a->shape=control(a,L"BUTTON",L"참고 사진으로 형태 보완",WS_TABSTOP|BS_AUTOCHECKBOX,SHAPE);SendMessage(a->shape,BM_SETCHECK,BST_CHECKED,0);
        for(int i=0;i<4;i++)if(i!=2)SendMessage(a->labels[i],WM_SETFONT,(WPARAM)a->heading,TRUE);
        a->labels[4]=control(a,L"STATIC",L"저장 형식",0,0);SendMessage(a->labels[4],WM_SETFONT,(WPARAM)a->heading,TRUE);
        a->labels[5]=control(a,L"STATIC",L"인쇄 크기 · 긴 변 (mm)",0,0);
        const wchar_t *formats[]={L"GLB",L"STL",L"STEP",L"3MF"};const int format_ids[]={GLB,STL,STEP,THREEMF};
        for(int i=0;i<4;i++)a->formats[i]=control(a,L"BUTTON",formats[i],WS_TABSTOP|BS_AUTOCHECKBOX,format_ids[i]);
        SendMessage(a->formats[0],BM_SETCHECK,BST_CHECKED,0);
        a->cad_size=control(a,L"EDIT",L"100",WS_BORDER|WS_TABSTOP|ES_NUMBER|ES_CENTER,CADSIZE);SendMessage(a->cad_size,EM_SETLIMITTEXT,5,0);
        a->choose=control(a,L"BUTTON",L"사진 첨부…",WS_TABSTOP,PHOTO);a->example=control(a,L"BUTTON",L"예제 사진",WS_TABSTOP,EXAMPLE);
        a->filename=control(a,L"STATIC",L"JPG · PNG · WEBP",SS_PATHELLIPSIS,0);
        a->style=control(a,L"STATIC",L"로우폴리 · 자동",0,0);
        a->quality=control(a,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP,QUALITY);SendMessage(a->quality,CB_ADDSTRING,0,(LPARAM)L"빠른 생성");SendMessage(a->quality,CB_ADDSTRING,0,(LPARAM)L"입체 우선");SendMessage(a->quality,CB_SETCURSEL,1,0);
        a->generate=control(a,L"BUTTON",L"3D 생성하기",WS_TABSTOP|BS_DEFPUSHBUTTON,GENERATE);a->cancel=control(a,L"BUTTON",L"작업 취소",WS_TABSTOP,CANCEL);
        a->status=control(a,L"STATIC",L"사진을 선택하세요.",0,0);a->bar=control(a,PROGRESS_CLASSW,L"",PBS_MARQUEE,0);
        a->open=control(a,L"BUTTON",L"GLB 열기…",WS_TABSTOP,OPEN);a->folder=control(a,L"BUTTON",L"저장 폴더 열기",WS_TABSTOP,FOLDER);EnableWindow(a->folder,FALSE);
        a->save=control(a,L"BUTTON",L"선택 형식으로 저장",WS_TABSTOP,SAVE);
        a->info=control(a,L"STATIC",L"",0,0);
        a->viewport=viewer_create(w,GetModuleHandleW(NULL));if(!a->viewport)return -1;
        DragAcceptFiles(w,TRUE);busy(a,0);layout(a);return 0;}
    case WM_SIZE:layout(a);InvalidateRect(w,NULL,TRUE);return 0;
    case WM_GETMINMAXINFO:((MINMAXINFO*)lp)->ptMinTrackSize.x=1000;((MINMAXINFO*)lp)->ptMinTrackSize.y=880;return 0;
    case WM_PAINT:{PAINTSTRUCT p;HDC dc=BeginPaint(w,&p);paint(a,dc);EndPaint(w,&p);return 0;}
    case WM_CTLCOLORSTATIC:case WM_CTLCOLORBTN:SetBkColor((HDC)wp,RGB(245,245,245));SetTextColor((HDC)wp,RGB(40,40,40));return (LRESULT)a->background;
    case WM_COMMAND:{int id=LOWORD(wp);
        if(id==QUALITY_HELP){MessageBoxW(w,L"모든 동물에 같은 각진 로우폴리 스타일을 적용합니다.\n\n면 수는 프로그램이 자동으로 정합니다. 귀·주둥이·턱·발 등 동물의 큰 형태를 살리며 눈 무늬는 지웁니다. 얼굴 위치가 불확실하면 단색 털색을 사용합니다.\n\n입체 우선: Python TripoSG로 몸통·주둥이·다리의 전체 3D 형상을 생성합니다. NVIDIA GPU가 필요하며 첫 사용 시 모델 약 8 GB를 받습니다. 가려지거나 잘린 부위는 추정입니다.\n\n빠른 생성: 기존 TripoSR 경로이며 CPU에서도 작동합니다. 두 모드 모두 각진 로우폴리로 마무리합니다.\n\n기존 모델을 다시 저장할 때는 형상을 바꾸지 않습니다.",L"모델 스타일 / 품질 안내",MB_OK|MB_ICONINFORMATION);return 0;}
        if(id==FORMAT_HELP){MessageBoxW(w,L"여러 형식을 함께 선택할 수 있습니다.\n\nGLB: 색상과 각진 면 표현을 포함한 3D 파일\nSTL: 색상 없는 3D 프린팅용 삼각형 형상\nSTEP: 색상 없는 삼각형 평면 CAD 솔리드\n3MF: 크기 단위와 표면 색을 포함한 3D 프린팅용 모델\n\nSTL·STEP·3MF는 지정한 긴 변(mm)으로 저장합니다. 3MF는 슬라이서에서 열어 프린터에 맞는 출력 설정을 선택하세요. 색상 출력은 슬라이서·프린터 지원에 따라 달라집니다.\n\n이미 만든 모델도 ‘선택 형식으로 저장’으로 재생성 없이 저장할 수 있습니다.",L"저장 형식 안내",MB_OK|MB_ICONINFORMATION);return 0;}
        if(id==CANCEL&&a->busy){SetEvent(a->job.cancel);SetWindowTextW(a->status,L"작업을 취소하는 중…");EnableWindow(a->cancel,FALSE);return 0;}
        if(id==FOLDER&&a->folder_path[0]){ShellExecuteW(w,L"open",a->folder_path,NULL,NULL,SW_SHOWNORMAL);return 0;}
        if(a->busy)return 0;
        if((id>=GLB&&id<=STEP)||id==THREEMF){busy(a,0);return 0;}
        if(id==PHOTO)browse(a,0);else if(id==OPEN)browse(a,1);else if(id==GENERATE)generate(a,0);else if(id==SAVE)generate(a,1);else if(id==EXAMPLE){wchar_t root[FS_PATH],path[FS_PATH];if(fs_root(root)){fs_join(path,root,L"assets\\red-fox.jpg");load_photo(a,path);}}return 0;}
    case WM_DROPFILES:{HDROP drop=(HDROP)wp;wchar_t path[FS_PATH];if(!a->busy&&DragQueryFileW(drop,0xFFFFFFFF,NULL,0)==1&&DragQueryFileW(drop,0,path,FS_PATH)){
        if(!_wcsicmp(PathFindExtensionW(path),L".glb"))load_model(a,path);else load_photo(a,path);}DragFinish(drop);return 0;}
    case PROGRESS_MESSAGE:SetWindowTextW(a->status,(wchar_t*)lp);free((void*)lp);return 0;
    case COMPLETE_MESSAGE:{WaitForSingleObject(a->worker,INFINITE);CloseHandle(a->worker);a->worker=NULL;CloseHandle(a->job.cancel);a->job.cancel=NULL;busy(a,0);
        if(a->closing){DestroyWindow(w);return 0;}
        if(wp){if(a->saving)mesh_free(&a->job.preview);else show_model(a,&a->job.preview);
            wcscpy_s(a->folder_path,FS_PATH,a->job.output);EnableWindow(a->folder,TRUE);wchar_t text[FS_ERROR],formats[40]=L"";
            if(a->job.formats&EXPORT_GLB)wcscat_s(formats,40,L"GLB ");if(a->job.formats&EXPORT_STL)wcscat_s(formats,40,L"STL ");if(a->job.formats&EXPORT_STEP)wcscat_s(formats,40,L"STEP ");
            if(a->job.formats&EXPORT_3MF)wcscat_s(formats,40,L"3MF ");
            if(a->saving)swprintf_s(text,FS_ERROR,L"현재 모델 · 삼각형 %u개\n%s저장 완료\n재생성 없이 저장했습니다.",a->job.final_triangles,formats);
            else swprintf_s(text,FS_ERROR,L"%s · 색상 참고 %d장\n%u개 · %s\n%s저장 완료",a->job.species,a->job.reference_count,a->job.final_triangles,a->job.volumetric?L"전체 입체 형상":a->job.volume_head?(a->job.volume_legs?L"얼굴·다리 입체 보완":L"얼굴 입체 보완"):(a->job.observed_surface?L"사진 윤곽·깊이 보완":(a->job.shape_used?L"참고 뒷면 보완":L"TripoSR 원형")),formats);SetWindowTextW(a->status,text);
        }else{mesh_free(&a->job.preview);SetWindowTextW(a->status,a->job.error);if(wcscmp(a->job.error,L"생성을 취소했습니다."))MessageBoxW(w,a->job.error,L"작업 결과",MB_OK|MB_ICONWARNING);}return 0;}
    case WM_CLOSE:if(a->busy){a->closing=1;SetEvent(a->job.cancel);EnableWindow(w,FALSE);return 0;}DestroyWindow(w);return 0;
    case WM_DESTROY:photo_free(&a->photo);mesh_free(&a->mesh);mesh_free(&a->job.preview);DeleteObject(a->font);DeleteObject(a->title);DeleteObject(a->heading);DeleteObject(a->background);DeleteObject(a->white);PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(w,msg,wp,lp);
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE previous,LPWSTR command,int show){
    (void)previous;(void)command;SetProcessDPIAware();INITCOMMONCONTROLSEX controls={sizeof(controls),ICC_PROGRESS_CLASS|ICC_STANDARD_CLASSES};InitCommonControlsEx(&controls);
    CoInitializeEx(NULL,COINIT_APARTMENTTHREADED);WNDCLASSW c={0};c.hInstance=instance;c.lpfnWndProc=procedure;c.lpszClassName=L"AAAnimalStudio";c.hCursor=LoadCursor(NULL,IDC_ARROW);RegisterClassW(&c);
    HWND w=CreateWindowExW(0,c.lpszClassName,L"AAAnimal Studio",WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,CW_USEDEFAULT,CW_USEDEFAULT,1230,880,NULL,NULL,instance,NULL);if(!w)return 1;
    ShowWindow(w,show);UpdateWindow(w);
    int argc=0;LPWSTR *argv=CommandLineToArgvW(GetCommandLineW(),&argc);if(argv&&argc==2){if(!_wcsicmp(PathFindExtensionW(argv[1]),L".glb"))load_model(&app,argv[1]);else load_photo(&app,argv[1]);}if(argv)LocalFree(argv);
    MSG msg;while(GetMessageW(&msg,NULL,0,0)>0){if(!IsDialogMessageW(w,&msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}}
    CoUninitialize();return (int)msg.wParam;
}
