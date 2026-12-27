#include <windows.h>
#include <stdio.h>
static HDC mem; static HBITMAP bmp; static int down,lx,ly,size=4; static COLORREF col=RGB(30,30,30); static HWND count,sz;
static const COLORREF pal[]={RGB(30,30,30),RGB(210,50,45),RGB(235,150,30),RGB(60,150,70),RGB(40,110,190),RGB(140,70,160),RGB(255,255,255)};
static LRESULT CALLBACK wp(HWND h,UINT m,WPARAM w,LPARAM l){
    switch(m){
    case WM_CREATE:{ HDC d=GetDC(h); mem=CreateCompatibleDC(d); bmp=CreateCompatibleBitmap(d,600,360); SelectObject(mem,bmp); ReleaseDC(h,d);
        RECT r={0,0,600,360}; FillRect(mem,&r,(HBRUSH)GetStockObject(WHITE_BRUSH));
        CreateWindow("BUTTON","Clear",WS_CHILD|WS_VISIBLE,490,6,100,28,h,(HMENU)1,NULL,NULL);
        CreateWindow("BUTTON","Thick brush",WS_CHILD|WS_VISIBLE|BS_AUTOCHECKBOX,360,6,120,28,h,(HMENU)2,NULL,NULL);
        count=CreateWindow("STATIC","0 strokes",WS_CHILD|WS_VISIBLE,250,12,100,20,h,NULL,NULL,NULL); return 0; }
    case WM_COMMAND: if(LOWORD(w)==1&&MessageBox(h,"Clear the whole picture?","Paint",MB_YESNO)==IDYES){ RECT r={0,0,600,360}; FillRect(mem,&r,(HBRUSH)GetStockObject(WHITE_BRUSH)); InvalidateRect(h,NULL,FALSE); }
        if(LOWORD(w)==2) size=SendMessage((HWND)l,BM_GETCHECK,0,0)?12:4; return 0;
    case WM_LBUTTONDOWN: lx=LOWORD(l); ly=HIWORD(l)-40; if(ly<0){ int i=(lx-10)/32; if(i>=0&&i<7){col=pal[i];InvalidateRect(h,NULL,FALSE);} return 0; } down=1; SetCapture(h); /* fall through */
    case WM_MOUSEMOVE: if(down){ int x=(short)LOWORD(l),y=(short)HIWORD(l)-40; HPEN p=CreatePen(PS_SOLID,size,col),o=SelectObject(mem,p); MoveToEx(mem,lx,ly,NULL); LineTo(mem,x,y); SelectObject(mem,o); DeleteObject(p); lx=x; ly=y; InvalidateRect(h,NULL,FALSE);} return 0;
    case WM_LBUTTONUP: if(down){ static int n; char b[40]; down=0; ReleaseCapture(); n++; sprintf(b,"%d stroke%s",n,n==1?"":"s"); SetWindowText(count,b);} return 0;
    case WM_PAINT:{ PAINTSTRUCT ps; HDC d=BeginPaint(h,&ps); for(int i=0;i<7;i++){ HBRUSH b=CreateSolidBrush(pal[i]); SelectObject(d,b); SelectObject(d,GetStockObject(BLACK_PEN)); if(col==pal[i]) Rectangle(d,8+i*32,5,38+i*32,35); else Ellipse(d,10+i*32,7,36+i*32,33); DeleteObject(b);} BitBlt(d,0,40,600,360,mem,0,0,SRCCOPY); EndPaint(h,&ps); return 0; }
    case WM_DESTROY: PostQuitMessage(0); return 0; }
    return DefWindowProc(h,m,w,l); }
int WINAPI WinMain(HINSTANCE i,HINSTANCE p,LPSTR c,int s){ WNDCLASS k={0}; k.lpfnWndProc=wp; k.hInstance=i; k.lpszClassName="paint"; k.hCursor=LoadCursor(NULL,IDC_ARROW); k.hbrBackground=(HBRUSH)(COLOR_BTNFACE+1); RegisterClass(&k);
    CreateWindow("paint","Paint (Windows app)",WS_OVERLAPPEDWINDOW|WS_VISIBLE,CW_USEDEFAULT,CW_USEDEFAULT,616,439,NULL,NULL,i,NULL); MSG m; while(GetMessage(&m,NULL,0,0)>0){ TranslateMessage(&m); DispatchMessage(&m);} return (int)m.wParam; }
