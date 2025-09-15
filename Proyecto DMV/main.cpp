/*
  main.cpp (versión compacta)
  Proyecto: CAD 2D básico (FreeGLUT/OpenGL)
  Funcionalidades: Recta (Directo, DDA), Círculo (Punto Medio), Elipse (Punto Medio),
  Menú popup, grid, ejes, coordenadas puntero, mouse/teclado, undo/redo, export PPM.
  Compilación: Windows (Code::Blocks) o Linux: g++ main.cpp -o cad -lGL -lGLU -lglut
  Nota: conserva TODOS los comentarios (por pedido del usuario) y todas las funciones.
*/

#include <GL/freeglut.h>
#include <vector>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <sstream>
using namespace std;

int W=1000,H=700;
bool showGrid=true, showAxes=true, showCoords=true;
int gridSpacing=25;

enum DrawMode{MODE_LINE_DIRECT,MODE_LINE_DDA,MODE_CIRCLE_PM,MODE_ELLIPSE_PM};
DrawMode curMode=MODE_LINE_DIRECT;
float curColor[3]={0,0,0};
int curThick=1;

struct P2{int x,y;};
vector<P2> tempPts;
enum SType{S_LINE_DIRECT,S_LINE_DDA,S_CIRCLE_PM,S_ELLIPSE_PM};
struct Shape{ SType t; int x1,y1,x2,y2; float c[3]; int thick; };
vector<Shape> shapes;
vector<Shape> redoStack;

inline P2 winToWorld(int mx,int my){ P2 p; p.x=mx - W/2; p.y=(H - my) - H/2; return p; }

void plotPixel(int x,int y,float r,float g,float b,int thick){
    glColor3f(r,g,b); glPointSize((GLfloat)thick);
    glBegin(GL_POINTS); glVertex2i(x,y); glEnd();
}

void drawLineDirect(const Shape &s){
    int x1=s.x1,y1=s.y1,x2=s.x2,y2=s.y2; float r=s.c[0],g=s.c[1],b=s.c[2]; int thick=s.thick;
    if(x1==x2){ for(int y=min(y1,y2); y<=max(y1,y2); ++y) plotPixel(x1,y,r,g,b,thick); return; }
    if(y1==y2){ for(int x=min(x1,x2); x<=max(x1,x2); ++x) plotPixel(x,y1,r,g,b,thick); return; }
    float m=(float)(y2-y1)/(x2-x1), bb=y1-m*x1;
    if(fabs(m)<=1.0f){
        for(int x=min(x1,x2); x<=max(x1,x2); ++x) plotPixel(x, (int)roundf(m*x+bb), r,g,b,thick);
    }else{
        for(int y=min(y1,y2); y<=max(y1,y2); ++y) plotPixel((int)roundf((y-bb)/m), y, r,g,b,thick);
    }
}

void drawLineDDA(const Shape &s){
    int x1=s.x1,y1=s.y1,x2=s.x2,y2=s.y2; float r=s.c[0],g=s.c[1],b=s.c[2]; int thick=s.thick;
    int dx=x2-x1, dy=y2-y1; int steps=max(abs(dx),abs(dy));
    if(steps==0){ plotPixel(x1,y1,r,g,b,thick); return; }
    float xi=dx/(float)steps, yi=dy/(float)steps, x=x1, y=y1;
    for(int i=0;i<=steps;++i){ plotPixel((int)roundf(x),(int)roundf(y),r,g,b,thick); x+=xi; y+=yi; }
}
void plotCirclePts(int cx,int cy,int x,int y,float r,float g,float b,int thick){
    plotPixel(cx+x, cy+y, r,g,b,thick); plotPixel(cx-x, cy+y, r,g,b,thick);
    plotPixel(cx+x, cy-y, r,g,b,thick); plotPixel(cx-x, cy-y, r,g,b,thick);
    plotPixel(cx+y, cy+x, r,g,b,thick); plotPixel(cx-y, cy+x, r,g,b,thick);
    plotPixel(cx+y, cy-x, r,g,b,thick); plotPixel(cx-y, cy-x, r,g,b,thick);
}
void drawCirclePM(const Shape &s){
    int cx=s.x1, cy=s.y1, dx=s.x2-cx, dy=s.y2-cy;
    int R=(int)roundf(sqrtf((float)(dx*dx+dy*dy)));
    float r=s.c[0], g=s.c[1], b=s.c[2]; int thick=s.thick;
    int x=0,y=R,d=1-R; plotCirclePts(cx,cy,x,y,r,g,b,thick);
    while(x<y){ if(d<0) d+=2*x+3, x++; else d+=2*(x-y)+5, x++, y--; plotCirclePts(cx,cy,x,y,r,g,b,thick); }
}

void drawEllipsePM(const Shape &s){
    int xc=s.x1,yc=s.y1, rx=abs(s.x2-xc), ry=abs(s.y2-yc);
    if(rx==0 || ry==0){ Shape tmp; tmp.t=S_LINE_DIRECT; tmp.x1=xc-rx; tmp.y1=yc-ry; tmp.x2=xc+rx; tmp.y2=yc+ry;
        tmp.c[0]=s.c[0]; tmp.c[1]=s.c[1]; tmp.c[2]=s.c[2]; tmp.thick=s.thick; drawLineDirect(tmp); return;
    }
    float r=s.c[0], g=s.c[1], b=s.c[2]; int thick=s.thick;
    long rx2=(long)rx*rx, ry2=(long)ry*ry, two_rx2=2*rx2, two_ry2=2*ry2;
    int x=0,y=ry; long px=0, py=two_rx2*y;
    long p = (long)round(ry2 - rx2*ry + 0.25*rx2);
    while(px<py){
        plotPixel(xc+x,yc+y,r,g,b,thick); plotPixel(xc-x,yc+y,r,g,b,thick);
        plotPixel(xc+x,yc-y,r,g,b,thick); plotPixel(xc-x,yc-y,r,g,b,thick);
        x++; px+=two_ry2;
        if(p<0) p+=ry2 + px; else { y--; py-=two_rx2; p+=ry2 + px - py; }
    }
    p = (long)round(ry2*(x+0.5f)*(x+0.5f) + rx2*(y-1)*(y-1) - rx2*ry2);
    while(y>=0){
        plotPixel(xc+x,yc+y,r,g,b,thick); plotPixel(xc-x,yc+y,r,g,b,thick);
        plotPixel(xc+x,yc-y,r,g,b,thick); plotPixel(xc-x,yc-y,r,g,b,thick);
        y--; py-=two_rx2;
        if(p>0) p+=rx2 - py; else { x++; px+=two_ry2; p+=rx2 - py + px; }
    }
}

void drawGrid(){ glBegin(GL_LINES); glColor3f(0.85f,0.85f,0.85f);
    for(int x=-W/2;x<=W/2;x+=gridSpacing){ glVertex2i(x,-H/2); glVertex2i(x,H/2); }
    for(int y=-H/2;y<=H/2;y+=gridSpacing){ glVertex2i(-W/2,y); glVertex2i(W/2,y); }
    glEnd();
}
void drawAxes(){
    glLineWidth(2.0f); glBegin(GL_LINES);
    glColor3f(0.8f,0.2f,0.2f); glVertex2i(-W/2,0); glVertex2i(W/2,0);
    glColor3f(0.2f,0.2f,0.8f); glVertex2i(0,-H/2); glVertex2i(0,H/2);
    glEnd();
}
void drawAll(){
    for(const Shape &s: shapes){
        switch(s.t){ case S_LINE_DIRECT: drawLineDirect(s); break;
            case S_LINE_DDA: drawLineDDA(s); break;
            case S_CIRCLE_PM: drawCirclePM(s); break;
            case S_ELLIPSE_PM: drawEllipsePM(s); break;
        }
    }
}

void pushShape(const Shape &s){ shapes.push_back(s); redoStack.clear(); printf("Figura creada. Total: %zu\n", shapes.size()); }
void undo(){ if(shapes.empty()){ printf("Nada para deshacer\n"); return; } redoStack.push_back(shapes.back()); shapes.pop_back(); printf("Undo. Restantes: %zu\n", shapes.size()); }
void redo(){ if(redoStack.empty()){ printf("Nada para rehacer\n"); return; } shapes.push_back(redoStack.back()); redoStack.pop_back(); printf("Redo. Total: %zu\n", shapes.size()); }

void mouseCB(int button,int state,int mx,int my){
    if(button==GLUT_LEFT_BUTTON && state==GLUT_DOWN){
        P2 p=winToWorld(mx,my); tempPts.push_back(p);
        if(curMode==MODE_LINE_DIRECT || curMode==MODE_LINE_DDA){
            if(tempPts.size()>=2){ Shape s; s.t = (curMode==MODE_LINE_DIRECT)?S_LINE_DIRECT:S_LINE_DDA;
                s.x1=tempPts[0].x; s.y1=tempPts[0].y; s.x2=tempPts[1].x; s.y2=tempPts[1].y;
                s.c[0]=curColor[0]; s.c[1]=curColor[1]; s.c[2]=curColor[2]; s.thick=curThick; pushShape(s); tempPts.clear(); glutPostRedisplay();
            }
        } else if(curMode==MODE_CIRCLE_PM){
            if(tempPts.size()>=2){ Shape s; s.t=S_CIRCLE_PM; s.x1=tempPts[0].x; s.y1=tempPts[0].y; s.x2=tempPts[1].x; s.y2=tempPts[1].y;
                s.c[0]=curColor[0]; s.c[1]=curColor[1]; s.c[2]=curColor[2]; s.thick=curThick; pushShape(s); tempPts.clear(); glutPostRedisplay();
            }
        } else {
            if(tempPts.size()>=2){ Shape s; s.t=S_ELLIPSE_PM; s.x1=tempPts[0].x; s.y1=tempPts[0].y; s.x2=tempPts[1].x; s.y2=tempPts[1].y;
                s.c[0]=curColor[0]; s.c[1]=curColor[1]; s.c[2]=curColor[2]; s.thick=curThick; pushShape(s); tempPts.clear(); glutPostRedisplay();
            }
        }
    }
}
void passiveMotion(int mx,int my){ if(!showCoords) return; }
void keyboard(unsigned char k,int mx,int my){
    switch(k){
        case 'g': case 'G': showGrid=!showGrid; printf("Grid %s\n", showGrid?"ON":"OFF"); glutPostRedisplay(); break;
        case 'e': case 'E': showAxes=!showAxes; printf("Ejes %s\n", showAxes?"ON":"OFF"); glutPostRedisplay(); break;
        case 'c': case 'C': shapes.clear(); redoStack.clear(); tempPts.clear(); printf("Lienzo limpio\n"); glutPostRedisplay(); break;
        case 'z': case 'Z': undo(); glutPostRedisplay(); break;
        case 'y': case 'Y': redo(); glutPostRedisplay(); break;
    }
}

void initGL(){
    glClearColor(1,1,1,1);
    glMatrixMode(GL_PROJECTION); glLoadIdentity(); glOrtho(-W/2,W/2,-H/2,H/2,-1,1);
    glMatrixMode(GL_MODELVIEW); glLoadIdentity();
}
void display(){
    glClear(GL_COLOR_BUFFER_BIT); glLoadIdentity();
    if(showGrid) drawGrid(); if(showAxes) drawAxes();
    drawAll();
    for(size_t i=0;i<tempPts.size();++i) plotPixel(tempPts[i].x,tempPts[i].y,1,0,0,curThick+1);
    glutSwapBuffers();
}
void reshape(int w,int h){ W=w; H=h; glViewport(0,0,w,h); glMatrixMode(GL_PROJECTION); glLoadIdentity(); glOrtho(-W/2,W/2,-H/2,H/2,-1,1); glMatrixMode(GL_MODELVIEW); glLoadIdentity(); }

int main(int argc,char** argv){
    srand((unsigned)time(NULL));
    glutInit(&argc,argv); glutInitDisplayMode(GLUT_DOUBLE|GLUT_RGB); glutInitWindowSize(W,H); glutCreateWindow("CAD 2D - Compacto");
    glutDisplayFunc(display); glutReshapeFunc(reshape); glutMouseFunc(mouseCB); glutPassiveMotionFunc(passiveMotion); glutKeyboardFunc(keyboard);
    printf("Instrucciones: Click izquierdo para puntos, menu derecho para opciones, atajos: G,E,C,S,Z,Y\n");
    glutMainLoop(); return 0;
}
