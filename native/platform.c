#include "fauna.h"
#include <shlobj.h>
#include <shlwapi.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

void fs_error(wchar_t *error,const wchar_t *message){wcsncpy_s(error,FS_ERROR,message,_TRUNCATE);}
int fs_join(wchar_t *out,const wchar_t *a,const wchar_t *b){return swprintf_s(out,FS_PATH,L"%s\\%s",a,b)>0;}
int fs_root(wchar_t *out){
    if(!GetModuleFileNameW(NULL,out,FS_PATH))return 0;PathRemoveFileSpecW(out);
    wchar_t probe[FS_PATH];
    for(int i=0;i<5;i++){fs_join(probe,out,L"ai\\triposr_bridge.py");if(PathFileExistsW(probe))return 1;if(!PathRemoveFileSpecW(out))break;}
    return 0;
}
void fs_status(Job *job,const wchar_t *message){if(job->progress)job->progress(job->context,message);}
int fs_cancelled(Job *job){
    if(job->cancel&&WaitForSingleObject(job->cancel,0)==WAIT_OBJECT_0){fs_error(job->error,L"생성을 취소했습니다.");return 1;}return 0;
}
int fs_default_output(wchar_t *out){
    PWSTR documents=NULL;GUID id;wchar_t base[FS_PATH],name[100];SYSTEMTIME time;
    if(FAILED(SHGetKnownFolderPath(&FOLDERID_Documents,0,NULL,&documents)))return 0;
    fs_join(base,documents,L"AAAnimal Studio");CoTaskMemFree(documents);GetLocalTime(&time);
    if(FAILED(CoCreateGuid(&id)))return 0;
    swprintf_s(name,100,L"%04u%02u%02u-%02u%02u%02u-%08lx",time.wYear,time.wMonth,time.wDay,time.wHour,time.wMinute,time.wSecond,id.Data1);
    return fs_join(out,base,name);
}
static void emit_line(Job *job,char *buffer,size_t *used,int flush){
    size_t start=0;
    for(size_t i=0;i<*used;i++)if(buffer[i]=='\n'||(flush&&i+1==*used)){
        size_t length=i-start+(buffer[i]=='\n'?0:1);if(length&&buffer[start+length-1]=='\r')length--;
        wchar_t line[FS_ERROR];int n=MultiByteToWideChar(CP_UTF8,0,buffer+start,(int)length,line,FS_ERROR-1);
        if(n>0){line[n]=0;fs_status(job,line);}start=i+1;
    }
    if(start){memmove(buffer,buffer+start,*used-start);*used-=start;}
}
int fs_python(Job *job,const wchar_t *mode,const wchar_t *input,const wchar_t *output,const wchar_t *log){
    wchar_t python[FS_PATH],script[FS_PATH],command[FS_PATH*4];
    /* A release includes an isolated, relocatable CPython runtime. */
    fs_join(python,job->root,L"runtime\\python.exe");
    if(!PathFileExistsW(python))fs_join(python,job->root,L".venv\\Scripts\\python.exe");
    fs_join(script,job->root,L"ai\\triposr_bridge.py");
    if(!PathFileExistsW(python)){fs_error(job->error,L"AI 실행 환경이 없습니다. 설치 프로그램을 다시 실행하거나 개발 환경에서 setup_ai.cmd를 실행하세요.");return 0;}
    if(wcschr(input,L'"')||wcschr(output,L'"')){fs_error(job->error,L"잘못된 파일 경로입니다.");return 0;}
    if(swprintf_s(command,FS_PATH*4,L"\"%s\" -E -s -X utf8 -u \"%s\" %s --input \"%s\" --output \"%s\" --resolution %u",python,script,mode,input,output,job->resolution)<0)return 0;
    SECURITY_ATTRIBUTES sa={sizeof(sa),NULL,TRUE};HANDLE read=NULL,write=NULL,nullin=INVALID_HANDLE_VALUE,group=NULL;
    PROCESS_INFORMATION pi={0};STARTUPINFOW si={0};FILE *logfile=NULL;int ok=0;DWORD exitcode=1;
    if(!CreatePipe(&read,&write,&sa,0)||!SetHandleInformation(read,HANDLE_FLAG_INHERIT,0))goto done;
    nullin=CreateFileW(L"NUL",GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,&sa,OPEN_EXISTING,0,NULL);if(nullin==INVALID_HANDLE_VALUE)goto done;
    group=CreateJobObjectW(NULL,NULL);if(!group)goto done;
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits={0};limits.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if(!SetInformationJobObject(group,JobObjectExtendedLimitInformation,&limits,sizeof(limits)))goto done;
    si.cb=sizeof(si);si.dwFlags=STARTF_USESTDHANDLES;si.hStdInput=nullin;si.hStdOutput=si.hStdError=write;
    if(!CreateProcessW(python,command,NULL,NULL,TRUE,CREATE_NO_WINDOW|CREATE_SUSPENDED,NULL,job->root,&si,&pi))goto done;
    if(!AssignProcessToJobObject(group,pi.hProcess)){TerminateProcess(pi.hProcess,1);goto done;}
    if(ResumeThread(pi.hThread)==(DWORD)-1){TerminateJobObject(group,1);goto done;}
    CloseHandle(write);write=NULL;logfile=_wfopen(log,L"ab");
    char buffer[8192];size_t used=0;
    for(;;){
        if(fs_cancelled(job)){TerminateJobObject(group,2);WaitForSingleObject(pi.hProcess,5000);goto done;}
        DWORD available=0,n=0;
        if(PeekNamedPipe(read,NULL,0,NULL,&available,NULL)&&available){
            DWORD want=(DWORD)(sizeof(buffer)-used);if(want>available)want=available;
            if(ReadFile(read,buffer+used,want,&n,NULL)&&n){if(logfile){fwrite(buffer+used,1,n,logfile);fflush(logfile);}used+=n;emit_line(job,buffer,&used,used==sizeof(buffer));}
            continue;
        }
        if(WaitForSingleObject(pi.hProcess,80)==WAIT_OBJECT_0)break;
    }
    emit_line(job,buffer,&used,1);GetExitCodeProcess(pi.hProcess,&exitcode);ok=exitcode==0;
done:
    if(logfile)fclose(logfile);if(read)CloseHandle(read);if(write)CloseHandle(write);if(nullin!=INVALID_HANDLE_VALUE)CloseHandle(nullin);
    if(pi.hThread)CloseHandle(pi.hThread);if(pi.hProcess)CloseHandle(pi.hProcess);if(group)CloseHandle(group);
    if(!ok&&!job->error[0])fs_error(job->error,L"AI 모듈 실행에 실패했습니다. 작업 폴더의 inference.log를 확인하세요.");return ok;
}
