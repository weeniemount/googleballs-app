#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <math.h>
#include <time.h>
#include <stdio.h>
#include <math.h>

#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <timeapi.h>
#include <shellapi.h>

#ifdef USE_GDIPLUS
// gdiplus needs propidl.h for some reason on mingw
#include <propidl.h>
#include <gdiplus.h>
#endif

typedef struct {
    double x, y, z;
} Vector3;

typedef struct {
    unsigned char r, g, b, a; // 0..1
} Ball_Color;

typedef struct {
    Vector3 curPos, originalPos, targetPos, velocity;
    Ball_Color color;
    double radius, size;
    double friction;
    double springStrength;
} Ball_Point;

typedef struct {
    Vector3 mousePos;
    Ball_Point* points;
    size_t count;
} PointCollection;

typedef struct {
    PointCollection pc;
    HDC hdc;
    PAINTSTRUCT ps;
    BOOL running;
    int width;
    int height;
} App;

typedef struct {
    int x, y;
    int size;
    const uint32_t color;
} PointData;

static const double PI = 3.14159265359; // why not just pi :sob: (and then just multiply it)

static const PointData pointData[] = {
    {202, 78, 9, 0xed9d33}, {348, 83, 9, 0xd44d61}, {256, 69, 9, 0x4f7af2},
    {214, 59, 9, 0xef9a1e}, {265, 36, 9, 0x4976f3}, {300, 78, 9, 0x269230},
    {294, 59, 9, 0x1f9e2c}, {45, 88, 9, 0x1c48dd}, {268, 52, 9, 0x2a56ea},
    {73, 83, 9, 0x3355d8}, {294, 6, 9, 0x36b641}, {235, 62, 9, 0x2e5def},
    {353, 42, 8, 0xd53747}, {336, 52, 8, 0xeb676f}, {208, 41, 8, 0xf9b125},
    {321, 70, 8, 0xde3646}, {8, 60, 8, 0x2a59f0}, {180, 81, 8, 0xeb9c31},
    {146, 65, 8, 0xc41731}, {145, 49, 8, 0xd82038}, {246, 34, 8, 0x5f8af8},
    {169, 69, 8, 0xefa11e}, {273, 99, 8, 0x2e55e2}, {248, 120, 8, 0x4167e4},
    {294, 41, 8, 0x0b991a}, {267, 114, 8, 0x4869e3}, {78, 67, 8, 0x3059e3},
    {294, 23, 8, 0x10a11d}, {117, 83, 8, 0xcf4055}, {137, 80, 8, 0xcd4359},
    {14, 71, 8, 0x2855ea}, {331, 80, 8, 0xca273c}, {25, 82, 8, 0x2650e1},
    {233, 46, 8, 0x4a7bf9}, {73, 13, 8, 0x3d65e7}, {327, 35, 6, 0xf47875},
    {319, 46, 6, 0xf36764}, {256, 81, 6, 0x1d4eeb}, {244, 88, 6, 0x698bf1},
    {194, 32, 6, 0xfac652}, {97, 56, 6, 0xee5257}, {105, 75, 6, 0xcf2a3f},
    {42, 4, 6, 0x5681f5}, {10, 27, 6, 0x4577f6}, {166, 55, 6, 0xf7b326},
    {266, 88, 6, 0x2b58e8}, {178, 34, 6, 0xfacb5e}, {100, 65, 6, 0xe02e3d},
    {343, 32, 6, 0xf16d6f}, {59, 5, 6, 0x507bf2}, {27, 9, 6, 0x5683f7},
    {233, 116, 6, 0x3158e2}, {123, 32, 6, 0xf0696c}, {6, 38, 6, 0x3769f6},
    {63, 62, 6, 0x6084ef}, {6, 49, 6, 0x2a5cf4}, {108, 36, 6, 0xf4716e},
    {169, 43, 6, 0xf8c247}, {137, 37, 6, 0xe74653}, {318, 58, 6, 0xec4147},
    {226, 100, 5, 0x4876f1}, {101, 46, 5, 0xef5c5c}, {226, 108, 5, 0x2552ea},
    {17, 17, 5, 0x4779f7}, {232, 93, 5, 0x4b78f1}
};
static const size_t N = sizeof(pointData) / sizeof(pointData[0]);

// Logo size calculation shit (TO FUCKING MAKE IT CENTERED AND RESPONSIVE FUCK)
static void compute_pointdata_bounds(double* w, double* h) {
    int minX = 9999, maxX = -9999;
    int minY = 9999, maxY = -9999;

    for (size_t i = 0; i < N; i++) {
        if (pointData[i].x < minX) minX = pointData[i].x;
        if (pointData[i].x > maxX) maxX = pointData[i].x;
        if (pointData[i].y < minY) minY = pointData[i].y;
        if (pointData[i].y > maxY) maxY = pointData[i].y;
    }

    *w = maxX - minX;
    *h = maxY - minY;
}

// Physics and rendering
static void point_update(Ball_Point* p, float dt) {
    if(dt < 0.01) dt = 0.01;

    dt /= 0.03333333;

    // X axis spring physics
    double dx = p->targetPos.x - p->curPos.x;
    double ax = dx * p->springStrength * dt;
    p->velocity.x += ax;
    p->velocity.x *= pow(p->friction, dt);

    if (fabs(dx) < 0.1 && fabs(p->velocity.x) < 0.01) {
        p->curPos.x = p->targetPos.x;
        p->velocity.x = 0.0;
    } else {
        p->curPos.x += p->velocity.x*dt;
    }

    // Y axis spring physics
    double dy = p->targetPos.y - p->curPos.y;
    double ay = dy * p->springStrength*dt;
    p->velocity.y += ay;
    p->velocity.y *= pow(p->friction, dt);

    if (fabs(dy) < 0.1 && fabs(p->velocity.y) < 0.01) {
        p->curPos.y = p->targetPos.y;
        p->velocity.y = 0.0;
    } else {
        p->curPos.y += p->velocity.y*dt;
    }

    // Z axis (depth) based on distance from original position
    double dox = p->originalPos.x - p->curPos.x;
    double doy = p->originalPos.y - p->curPos.y;
    double dd = (dox * dox) + (doy * doy);
    double d = sqrt(dd);

    p->targetPos.z = d / 100.0 + 1.0;
    double dz = p->targetPos.z - p->curPos.z;
    double az = dz * p->springStrength*dt;
    p->velocity.z += az;
    p->velocity.z *= pow(p->friction, dt);

    if (fabs(dz) < 0.01 && fabs(p->velocity.z) < 0.001) {
        p->curPos.z = p->targetPos.z;
        p->velocity.z = 0.0;
    } else {
        p->curPos.z += p->velocity.z*dt;
    }

    // Update radius based on depth
    p->radius = p->size * p->curPos.z;
    if (p->radius < 1.0) p->radius = 1.0;
}

#ifdef USE_GDIPLUS
GpGraphics *gp_graphics;
GpBrush *gp_brush;

static void point_draw(App *app, Ball_Point* p) {
    (void)app;
    int radius = p->radius*1.5;
    int x = p->curPos.x-(radius/2);
    int y = p->curPos.y-(radius/2);
    GdipSetSolidFillColor(gp_brush, (p->color.b << 0) | (p->color.g << 8) | (p->color.r << 16) | (0xff << 24));
    GdipFillEllipse(gp_graphics, gp_brush, x, y, radius+(radius/2), radius+(radius/2));
}
#else
static void point_draw(App *app, Ball_Point* p) {
    // this code looks like shit
    // but it works so ¯\_(ツ)_/¯
    int radius = p->radius*1.5;
    int x = p->curPos.x-(radius/2);
    int y = p->curPos.y-(radius/2);
    int xr = p->curPos.x+radius;
    int yr = p->curPos.y+radius;
    SelectObject(app->hdc, GetStockObject(DC_BRUSH));
    SetDCPenColor(app->hdc, RGB(p->color.r, p->color.g, p->color.b)); 
    SetDCBrushColor(app->hdc, RGB(p->color.r, p->color.g, p->color.b)); 
    Ellipse(app->hdc, x, y, xr, yr);
}
#endif

static void point_collection_update(PointCollection* pc, float dt) {
    for (size_t i = 0; i < pc->count; ++i) {
        Ball_Point* point = &pc->points[i];

        double dx = pc->mousePos.x - point->curPos.x;
        double dy = pc->mousePos.y - point->curPos.y;
        double d = sqrt(dx * dx + dy * dy);

        if (d < 150.0) {
            point->targetPos.x = point->curPos.x - dx;
            point->targetPos.y = point->curPos.y - dy;
        } else {
            point->targetPos.x = point->originalPos.x;
            point->targetPos.y = point->originalPos.y;
        }

        point_update(point, dt);
    }
}

static void point_collection_draw(App *app, PointCollection* pc) {
    SelectObject(app->hdc, GetStockObject(DC_PEN));
    SetDCPenColor(app->hdc, RGB(255, 255, 255));
    for (size_t i = 0; i < pc->count; ++i) {
        point_draw(app, &pc->points[i]);
    }
}

static double getTime() {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    double ms = ((double)ts.tv_sec*1000.0f) + ((double)ts.tv_nsec/1000000.0f);
    return ms;
}

unsigned char points[32768] = {0};

// App setup
static void app_init_points(App* app) {
    app->pc.points = (Ball_Point *)malloc(N*sizeof(Ball_Point));
    app->pc.count = N;

    double logoW, logoH;
    compute_pointdata_bounds(&logoW, &logoH);

    // divide it by 2 to be in the center (vewy logic :nerd:)
    double centerX = (app->width / 2.0) - (logoW / 2.0);
    double centerY = (app->height / 2.0) - (logoH / 2.0);

    for (size_t i = 0; i < N; ++i) {
        Ball_Point* p = &app->pc.points[i];
        double x = centerX + pointData[i].x;
        double y = centerY + pointData[i].y;

        p->curPos.x = x; p->curPos.y = y; p->curPos.z = 0.0;
        p->originalPos = p->curPos;
        p->targetPos = p->curPos;
        p->velocity.x = p->velocity.y = p->velocity.z = 0.0;
        p->size = (double)pointData[i].size;
        p->radius = p->size;
        p->friction = 0.8;
        p->springStrength = 0.1;
        p->color = (Ball_Color){ .r = pointData[i].color >> 16 & 0xff, .g = pointData[i].color >> 8 & 0xff, .b = pointData[i].color & 0xff };
    }
}

void update(App *app, float dt) {
    point_collection_update(&app->pc, dt);
}

int mx;
int my;

#define ID_DARKMODE 1
#define ID_FPSLIMIT 2
#define ID_ABOUT 3
BOOL darkModeEnabled = FALSE;
BOOL fpsLimitEnabled = FALSE;

void draw(App *app) {
    // Background white
    if(darkModeEnabled)
    	SetDCBrushColor(app->hdc, RGB(26, 26, 26));
    else 
    	SetDCBrushColor(app->hdc, RGB(255, 255, 255));
    FillRect(app->hdc, &app->ps.rcPaint, GetStockObject(DC_BRUSH));

    // Draw points
    point_collection_draw(app, &app->pc);
}

App app;
double dt = 1.0/60.0;
double lastFrameTime = 0;
HICON logo;

LRESULT __attribute__((stdcall)) Wndproc(
  HWND hwnd,
  UINT umsg,
  WPARAM wparam,
  LPARAM lparam
) {
	switch(umsg) {
		case WM_CLOSE:
			app.running = FALSE;
			return 0;
		case WM_MOUSEMOVE:
			app.pc.mousePos.x = GET_X_LPARAM(lparam);
			app.pc.mousePos.y = GET_Y_LPARAM(lparam);	
			return 0;
		case WM_PAINT:
			dt = (getTime()-lastFrameTime)/(double)1000.0;
			HDC mainhdc = BeginPaint(hwnd, &app.ps);
			app.hdc = CreateCompatibleDC(mainhdc);
			RECT rect = app.ps.rcPaint;
			HBITMAP bitmap = CreateCompatibleBitmap(mainhdc,
					rect.right-rect.left, rect.bottom-rect.top);
			SelectObject(app.hdc, bitmap);
			#ifdef USE_GDIPLUS
    			GdipCreateFromHDC(app.hdc, &gp_graphics);
			GdipSetSmoothingMode(gp_graphics, SmoothingModeAntiAlias);
			#endif
			draw(&app);
			BitBlt(mainhdc, 0, 0, rect.right, rect.bottom, app.hdc, 0, 0, SRCCOPY);
			#ifdef USE_GDIPLUS
			GdipDeleteGraphics(gp_graphics);
			#endif
			// double buffering
			DeleteObject(bitmap);
			DeleteDC(app.hdc);
#if 0
			char fpsrate[64];
			sprintf(fpsrate, "%lf dt (%lf FPS)\n", dt, 1.0/dt);
			DrawTextA(mainhdc, fpsrate, -1, &(RECT){0, 0, 500, 500}, DT_TOP);
#endif
			EndPaint(hwnd, &app.ps);
			lastFrameTime = getTime();

			// cap to 1000fps because it's too fast
			double timeToSleep = (fpsLimitEnabled ? 33: 1)-(dt/1000);
			if(timeToSleep > 0) Sleep(timeToSleep);

			return 0;
		case WM_ERASEBKGND:
			return 1;
		case WM_SIZE:
			app.width = LOWORD(lparam);
    			app.height = HIWORD(lparam);
			app_init_points(&app);
			return 0;
 		case WM_COMMAND:
			HMENU menu = GetMenu(hwnd);
			switch(wparam) {
				case ID_DARKMODE: {
					darkModeEnabled = !darkModeEnabled;
					CheckMenuItem(menu, wparam, 
							darkModeEnabled ? MF_CHECKED : MF_UNCHECKED);
					break;
				}
				case ID_FPSLIMIT: {
					fpsLimitEnabled = !fpsLimitEnabled;
					CheckMenuItem(menu, wparam, 
							fpsLimitEnabled ? MF_CHECKED : MF_UNCHECKED);
					break;
				}
				case ID_ABOUT: {
					ShellAbout(hwnd, L"About Google Balls (Win32)#Google Balls (Win32)", L"(c) alicecorp d.o.o", logo); 
					break;
				}
			}
			return FALSE;
		default:
			return DefWindowProcW(hwnd, umsg, wparam, lparam);
	};
};

int WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nShowCmd) {
    memset(&app, 0, sizeof(App));
    
    app.width = 800;
    app.height = 600;
    app.running = TRUE;

    app.pc.mousePos.x = 50; // app.width / 2.0;
    app.pc.mousePos.y = 50; // app.height / 2.0;
    
    app_init_points(&app);

    WNDCLASS class = {
	.lpfnWndProc = Wndproc,
    	.lpszClassName = L"GoogleBallsWindow",
	.hCursor = LoadCursorW(0, IDC_ARROW),
	.hIcon = LoadIcon(hInstance, MAKEINTRESOURCE(0)), 
    	.hInstance = hInstance,
	.lpszMenuName = L"BallsMenu",
	.style = CS_HREDRAW | CS_VREDRAW,
    };
    ATOM atom = RegisterClass(&class);

    logo = class.hIcon;
    HWND window = CreateWindow((LPCWSTR)atom, L"Google Balls",
		    WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 
        CW_USEDEFAULT, CW_USEDEFAULT, NULL, NULL, hInstance, NULL);

    if(!window) return 1;

#ifdef USE_GDIPLUS
	GdiplusStartupInput gdiplusStartupInput = {
		.GdiplusVersion = 1,
		.DebugEventCallback = NULL,
		.SuppressBackgroundThread = FALSE,
		.SuppressExternalCodecs = FALSE,
	};
	ULONG_PTR gdiplusToken;
	GdiplusStartup(&gdiplusToken, &gdiplusStartupInput, NULL);    
	GdipCreateSolidFill(0, &gp_brush);
#endif

    ShowWindow(window, TRUE);
    UpdateWindow(window);

    MSG msg;
    BOOL bRet;
    while(app.running)
    { 
        if(PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) {
		TranslateMessage(&msg); 
		DispatchMessage(&msg); 
        }
	update(&app, dt);
	InvalidateRect(window, NULL, TRUE);
	UpdateWindow(window);
    } 

   UnregisterClassA((LPCSTR)&atom, hInstance);

   #ifdef USE_GDIPLUS
   GdiplusShutdown(gdiplusToken);
   #endif
   return 0; 
}
