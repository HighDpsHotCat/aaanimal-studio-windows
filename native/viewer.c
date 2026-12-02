/* Embedded OpenGL viewport. No Python, browser, JavaScript or local web server. */
#include "fauna.h"
#include <windowsx.h>
#include <GL/gl.h>
#include <GL/glu.h>
#include <stdlib.h>
#include <math.h>

typedef struct {HDC dc;HGLRC gl;const Mesh *mesh;float yaw,pitch,distance,center[3],radius,floor;int drag,x,y;GLuint list;} View;
static void draw(HWND window,View *v){
    RECT r;GetClientRect(window,&r);int w=r.right,h=r.bottom;if(!v->gl||w<1||h<1)return;
    wglMakeCurrent(v->dc,v->gl);glViewport(0,0,w,h);glClearColor(.967f,.967f,.963f,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    glMatrixMode(GL_PROJECTION);glLoadIdentity();gluPerspective(38,(double)w/h,.01,100);
    glMatrixMode(GL_MODELVIEW);glLoadIdentity();glTranslatef(0,-.1f,-v->distance);
    GLfloat light[]={-3,6,5,0},fill[]={4,2,-3,0},ambient[]={.45f,.45f,.45f,1},diffuse[]={.7f,.7f,.7f,1},soft[]={.25f,.25f,.25f,1};
    glLightfv(GL_LIGHT0,GL_POSITION,light);glLightfv(GL_LIGHT0,GL_DIFFUSE,diffuse);glLightfv(GL_LIGHT1,GL_POSITION,fill);glLightfv(GL_LIGHT1,GL_DIFFUSE,soft);glLightModelfv(GL_LIGHT_MODEL_AMBIENT,ambient);
    glRotatef(v->pitch,1,0,0);glRotatef(v->yaw,0,1,0);
    {glDisable(GL_LIGHTING);glColor3f(.82f,.82f,.82f);glBegin(GL_LINES);
        for(int i=-10;i<=10;i++){float p=i*.2f;glVertex3f(p,v->floor,-2);glVertex3f(p,v->floor,2);glVertex3f(-2,v->floor,p);glVertex3f(2,v->floor,p);}glEnd();}
    if(v->mesh&&v->list){glEnable(GL_LIGHTING);glPushMatrix();float s=1/fmaxf(v->radius,1e-6f);glScalef(s,s,s);glTranslatef(-v->center[0],-v->center[1],-v->center[2]);glCallList(v->list);glPopMatrix();}
    SwapBuffers(v->dc);wglMakeCurrent(NULL,NULL);
}
static LRESULT CALLBACK procedure(HWND w,UINT msg,WPARAM wp,LPARAM lp){
    View *v=(View*)GetWindowLongPtrW(w,GWLP_USERDATA);
    switch(msg){
    case WM_CREATE:{
        v=calloc(1,sizeof(*v));if(!v)return -1;SetWindowLongPtrW(w,GWLP_USERDATA,(LONG_PTR)v);
        v->distance=4.2f;v->pitch=7;v->yaw=155;v->radius=1;v->floor=-1;v->dc=GetDC(w);
        PIXELFORMATDESCRIPTOR p={0};p.nSize=sizeof(p);p.nVersion=1;p.dwFlags=PFD_DRAW_TO_WINDOW|PFD_SUPPORT_OPENGL|PFD_DOUBLEBUFFER;p.iPixelType=PFD_TYPE_RGBA;p.cColorBits=32;p.cDepthBits=24;
        int format=ChoosePixelFormat(v->dc,&p);if(!format||!SetPixelFormat(v->dc,format,&p))return -1;
        v->gl=wglCreateContext(v->dc);if(!v->gl)return -1;wglMakeCurrent(v->dc,v->gl);
        glEnable(GL_DEPTH_TEST);glEnable(GL_NORMALIZE);glEnable(GL_LIGHT0);glEnable(GL_LIGHT1);glEnable(GL_COLOR_MATERIAL);glColorMaterial(GL_FRONT_AND_BACK,GL_AMBIENT_AND_DIFFUSE);glLightModeli(GL_LIGHT_MODEL_TWO_SIDE,GL_TRUE);glShadeModel(GL_SMOOTH);wglMakeCurrent(NULL,NULL);return 0;}
    case WM_PAINT:{PAINTSTRUCT p;BeginPaint(w,&p);if(v)draw(w,v);EndPaint(w,&p);return 0;}
    case WM_SIZE:InvalidateRect(w,NULL,FALSE);return 0;
    case WM_ERASEBKGND:return 1;
    case WM_LBUTTONDOWN:if(v){v->drag=1;v->x=GET_X_LPARAM(lp);v->y=GET_Y_LPARAM(lp);SetCapture(w);SetFocus(w);}return 0;
    case WM_LBUTTONUP:if(v)v->drag=0;ReleaseCapture();return 0;
    case WM_CAPTURECHANGED:if(v)v->drag=0;return 0;
    case WM_MOUSEMOVE:if(v&&v->drag){int x=GET_X_LPARAM(lp),y=GET_Y_LPARAM(lp);v->yaw+=(x-v->x)*.5f;v->pitch=fmaxf(-89,fminf(89,v->pitch+(y-v->y)*.5f));v->x=x;v->y=y;InvalidateRect(w,NULL,FALSE);}return 0;
    case WM_MOUSEWHEEL:if(v){v->distance=fmaxf(1.5f,fminf(15,v->distance*powf(.9f,GET_WHEEL_DELTA_WPARAM(wp)/120.f)));InvalidateRect(w,NULL,FALSE);}return 0;
    case WM_KEYDOWN:if(wp==VK_HOME){viewer_direction(w,4);return 0;}break;
    case WM_DESTROY:if(v){if(v->gl){wglMakeCurrent(v->dc,v->gl);if(v->list)glDeleteLists(v->list,1);wglMakeCurrent(NULL,NULL);wglDeleteContext(v->gl);}if(v->dc)ReleaseDC(w,v->dc);free(v);SetWindowLongPtrW(w,GWLP_USERDATA,0);}return 0;
    }
    return DefWindowProcW(w,msg,wp,lp);
}
HWND viewer_create(HWND parent,HINSTANCE instance){
    WNDCLASSW c={0};c.style=CS_OWNDC;c.lpfnWndProc=procedure;c.hInstance=instance;c.lpszClassName=L"FaunaCViewport";c.hCursor=LoadCursor(NULL,IDC_ARROW);RegisterClassW(&c);
    return CreateWindowExW(0,c.lpszClassName,L"3D 모델 보기",WS_CHILD|WS_VISIBLE|WS_TABSTOP,0,0,100,100,parent,NULL,instance,NULL);
}
void viewer_mesh(HWND w,const Mesh *m){
    View *v=(View*)GetWindowLongPtrW(w,GWLP_USERDATA);if(!v||!v->gl)return;
    v->mesh=m;wglMakeCurrent(v->dc,v->gl);if(v->list)glDeleteLists(v->list,1);v->list=0;
    if(m&&m->triangle_count){
        float lo[3],hi[3];mesh_bounds(m,lo,hi);v->radius=0;
        for(int k=0;k<3;k++){v->center[k]=(lo[k]+hi[k])/2;float r=(hi[k]-lo[k])/2;if(r>v->radius)v->radius=r;}
        v->floor=(lo[1]-v->center[1])/fmaxf(v->radius,1e-6f)-.015f;
        v->list=glGenLists(1);glNewList(v->list,GL_COMPILE);glBegin(GL_TRIANGLES);
        for(uint32_t i=0;i<m->triangle_count;i++)for(int k=0;k<3;k++){
            const Vertex *p=&m->vertices[m->triangles[i].v[k]];glColor4ubv(p->color);glNormal3fv(p->n);glVertex3fv(p->p);
        }glEnd();glEndList();
    }
    wglMakeCurrent(NULL,NULL);v->distance=4.2f;InvalidateRect(w,NULL,FALSE);
}
void viewer_direction(HWND w,int direction){
    View *v=(View*)GetWindowLongPtrW(w,GWLP_USERDATA);if(!v)return;
    if(direction==5){v->distance=fmaxf(1.5f,v->distance*.85f);}else if(direction==6){v->distance=fminf(15,v->distance/ .85f);}
    else{v->pitch=direction==3?89.f:(direction==4?7.f:0.f);v->yaw=direction==1?90.f:(direction==2?0.f:(direction==4?155.f:180.f));v->distance=4.2f;}
    InvalidateRect(w,NULL,FALSE);
}
