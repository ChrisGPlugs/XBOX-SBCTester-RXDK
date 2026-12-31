//-----------------------------------------------------------------------------
// File: main.cpp
//
// SBC Tester: shows everything a Steel Battalion controller reports, on one
// screen laid out like the controller's panel, and drives its button lights.
//
//   - Every button, toggle switch, lever, pedal, the tuner dial and the gear
//     lever are drawn where they sit on the real panel.
//   - Analog values are shown as the game reads them (8-bit), with the raw
//     16-bit value in small grey. Each axis is drawn green outside the game's
//     deadzone and grey inside it (values from the original game code).
//   - Each button's light follows its button; the gear lights follow the lever.
//   - Light test: at connect the lights run through their banks once. Holding
//     START for 2 s (or X on a gamepad) steps through: banks in turn, one
//     light at a time, back to following the buttons.
//   - Video: 1280x720 when the console allows 720p on an HDTV pack, otherwise
//     640x480 (progressive when 480p is allowed); 16:9 when widescreen is set.
//   - Demo mode (press A on a gamepad while no controller is connected) feeds
//     made-up reports, so the screen can be checked without the controller,
//     e.g. in xemu.
//   - Exit to the dashboard: hold EJECT for 2 s, or LT + RT + BACK on a pad for 1 s.
//
// Needs XDEVICE_TYPE_STEEL_BATTALION from RXDK-Libs (branch sbc-controller).
//
// Serial log markers: "SBCT READY", "SBCT SCREEN <name>",
// "SBCT device connected <port>" / "SBCT device removed <port>",
// "SBCT demo on|off", "SBCT light test", "SBCT exit".
//-----------------------------------------------------------------------------
#include <xtl.h>
#include <stdio.h>
#include <math.h>
#include <xbapp.h>
#include <xbfont.h>
#include <xbutil.h>
#include <xbinput.h>

// Build label (bottom right): tools/build.ps1 writes buildinfo.h with the
// release number, or "test build <commit>".
#if __has_include("buildinfo.h")
#include "buildinfo.h"
#endif
#ifndef SBCT_BUILD_LABEL
#define SBCT_BUILD_LABEL L"dev build"
#endif

//-----------------------------------------------------------------------------
// Controller description
//-----------------------------------------------------------------------------
static const WCHAR* g_strButtonNames[XINPUT_SB_BUTTON_COUNT] =
{
    L"Main Weapon", L"Sub Weapon (trigger)", L"Lock On", L"Eject", L"Cockpit Hatch",
    L"Ignition", L"Start", L"Open/Close", L"Map Zoom In/Out", L"Mode Select",
    L"Sub Monitor Mode Select", L"Main Monitor Zoom In", L"Main Monitor Zoom Out",
    L"F.S.S.", L"Manipulator", L"Line Color Change", L"Washing", L"Extinguisher",
    L"Chaff", L"Tank Detach", L"Override", L"Night Scope", L"F1", L"F2", L"F3",
    L"Main Weapon Control", L"Sub Weapon Control", L"Magazine Change",
    L"Comm 1", L"Comm 2", L"Comm 3", L"Comm 4", L"Comm 5", L"Sight Change (press)",
    L"Filt Control System", L"Oxygen Supply", L"Fuel Flow Rate", L"Buffer Material",
    L"VT-Location Measurement",
};

// A panel button: block, report bit, position in the block and short label.
// The blocks follow the real controller: 0 left, 1 centre, 2 right.
struct PANELBUTTON
{
    int          iBlock;
    int          iBit;
    FLOAT        x0, y0, x1, y1;
    const WCHAR* strLabel;
};

static const PANELBUTTON g_Buttons[] =
{
    // Centre block: communication buttons (tall, red)
    { 1, XINPUT_SB_BUTTON_COMM1,  10, 14,  30, 64, L"1" },
    { 1, XINPUT_SB_BUTTON_COMM2,  34, 14,  54, 64, L"2" },
    { 1, XINPUT_SB_BUTTON_COMM3,  58, 14,  78, 64, L"3" },
    { 1, XINPUT_SB_BUTTON_COMM4,  82, 14, 102, 64, L"4" },
    { 1, XINPUT_SB_BUTTON_COMM5, 106, 14, 126, 64, L"5" },
    // Centre block: function switches
    { 1, XINPUT_SB_BUTTON_F1,                132, 14, 170,  42, L"F1" },
    { 1, XINPUT_SB_BUTTON_TANK_DETACH,       174, 14, 212,  42, L"TANK DETACH" },
    { 1, XINPUT_SB_BUTTON_FSS,               216, 14, 254,  42, L"F.S.S." },
    { 1, XINPUT_SB_BUTTON_F2,                132, 46, 170,  74, L"F2" },
    { 1, XINPUT_SB_BUTTON_OVERRIDE,          174, 46, 212,  74, L"OVER-RIDE" },
    { 1, XINPUT_SB_BUTTON_MANIPULATOR,       216, 46, 254,  74, L"MANIPU-LATOR" },
    { 1, XINPUT_SB_BUTTON_F3,                132, 78, 170, 106, L"F3" },
    { 1, XINPUT_SB_BUTTON_NIGHT_SCOPE,       174, 78, 212, 106, L"NIGHT SCOPE" },
    { 1, XINPUT_SB_BUTTON_LINE_COLOR_CHANGE, 216, 78, 254, 106, L"LINE COLOR" },
    // Centre block: weapon controls
    { 1, XINPUT_SB_BUTTON_WASHING,              10, 200,  86, 226, L"WASHING" },
    { 1, XINPUT_SB_BUTTON_EXTINGUISHER,         92, 200, 168, 226, L"EXTINGUISHER" },
    { 1, XINPUT_SB_BUTTON_CHAFF,               174, 200, 250, 226, L"CHAFF" },
    { 1, XINPUT_SB_BUTTON_MAIN_WEAPON_CONTROL,  10, 232,  86, 258, L"MAIN" },
    { 1, XINPUT_SB_BUTTON_SUB_WEAPON_CONTROL,   92, 232, 168, 258, L"SUB" },
    { 1, XINPUT_SB_BUTTON_MAGAZINE_CHANGE,     174, 232, 250, 258, L"MAGAZINE CHANGE" },
    // Right block: buttons on the aiming lever
    { 2, XINPUT_SB_BUTTON_MAIN_WEAPON, 104, 22, 158,  48, L"MAIN WEAPON" },
    { 2, XINPUT_SB_BUTTON_LOCK_ON,     104, 52, 158,  78, L"LOCK ON" },
    { 2, XINPUT_SB_BUTTON_SUB_WEAPON,  104, 82, 158, 108, L"SUB WEAPON" },
    // Right block: eject, and the start-up column
    { 2, XINPUT_SB_BUTTON_EJECT,         166,  14, 212,  56, L"EJECT" },
    { 2, XINPUT_SB_BUTTON_COCKPIT_HATCH, 166, 150, 212, 176, L"COCKPIT HATCH" },
    { 2, XINPUT_SB_BUTTON_IGNITION,      166, 186, 212, 212, L"IGNITION" },
    { 2, XINPUT_SB_BUTTON_START,         166, 222, 212, 248, L"START" },
    // Right block: multi monitor and main monitor zoom
    { 2, XINPUT_SB_BUTTON_OPEN_CLOSE,              10, 158,  80, 182, L"OPEN/CLOSE" },
    { 2, XINPUT_SB_BUTTON_MAP_ZOOM_IN_OUT,         86, 158, 156, 182, L"MAP ZOOM IN/OUT" },
    { 2, XINPUT_SB_BUTTON_MODE_SELECT,             10, 186,  80, 210, L"MODE SELECT" },
    { 2, XINPUT_SB_BUTTON_SUB_MONITOR_MODE_SELECT, 86, 186, 156, 210, L"SUB MONITOR MODE SELECT" },
    { 2, XINPUT_SB_BUTTON_MAIN_MONITOR_ZOOM_IN,    10, 230,  80, 254, L"IN" },
    { 2, XINPUT_SB_BUTTON_MAIN_MONITOR_ZOOM_OUT,   86, 230, 156, 254, L"OUT" },
};
static const int NUM_BUTTONS = sizeof(g_Buttons) / sizeof(g_Buttons[0]);

// Toggle switches, where they sit in the left block: left to right Filt,
// Oxygen, Fuel, Buffer, VT-Location, zig-zagging up to the right (Fuel lowest,
// VT-Location highest). Filt and Oxygen have their labels above, the rest below.
struct TOGGLE { int iBit; const WCHAR* strLabel; FLOAT x, y; BOOL bLabelAbove; };
static const TOGGLE g_Toggles[] =
{
    { XINPUT_SB_TOGGLE_FILT_CONTROL_SYSTEM, L"FILT",    96, 234, TRUE  },
    { XINPUT_SB_TOGGLE_OXYGEN_SUPPLY,       L"OXYGEN", 122, 212, TRUE  },
    { XINPUT_SB_TOGGLE_FUEL_FLOW_RATE,      L"FUEL",   146, 247, FALSE },
    { XINPUT_SB_TOGGLE_BUFFER_MATERIAL,     L"BUFFER", 172, 226, FALSE },
    { XINPUT_SB_TOGGLE_VT_LOCATION,         L"VT-LOC", 198, 204, FALSE },
};

static const WCHAR* GearName( int iGear )
{
    switch( iGear )
    {
        case XINPUT_SB_GEAR_R:       return L"R";
        case XINPUT_SB_GEAR_N:       return L"N";
        case XINPUT_SB_GEAR_BETWEEN: return L"between gears";
        case 1: return L"1";
        case 2: return L"2";
        case 3: return L"3";
        case 4: return L"4";
        case 5: return L"5";
    }
    return L"?";
}

// The light that shows a gear, or 0 for none.
static int GearLight( int iGear )
{
    if( iGear == XINPUT_SB_GEAR_R ) return XINPUT_SB_LIGHT_GEAR_R;
    if( iGear == XINPUT_SB_GEAR_N ) return XINPUT_SB_LIGHT_GEAR_N;
    if( iGear >= XINPUT_SB_GEAR_1 && iGear <= XINPUT_SB_GEAR_5 )
        return XINPUT_SB_LIGHT_GEAR_1 + iGear - XINPUT_SB_GEAR_1;
    return 0;
}

// Lights that mirror the controls: buttons 3..32 own lights 4..33; one gear light.
static VOID LightsFromState( const XINPUT_STEEL_BATTALION* pSB, XINPUT_STEEL_BATTALION_LIGHTS* pLights )
{
    ZeroMemory( pLights, sizeof(*pLights) );
    for( int b = XINPUT_SB_BUTTON_EJECT; b <= XINPUT_SB_BUTTON_COMM5; b++ )
        if( XINPUT_SB_BUTTON_DOWN( pSB, b ) )
            XINPUT_SB_SET_LIGHT( pLights, b + 1, 15 );
    int iLight = GearLight( pSB->cGearLever );
    if( iLight )
        XINPUT_SB_SET_LIGHT( pLights, iLight, 15 );
}

static int ButtonLight( int iBit )
{
    return ( iBit >= XINPUT_SB_BUTTON_EJECT && iBit <= XINPUT_SB_BUTTON_COMM5 ) ? iBit + 1 : 0;
}

//-----------------------------------------------------------------------------
// Analog values as the games read them (Steel Battalion and Line of Contact;
// see ORIGINAL_DEADZONES.md in the repository's docs). The games use the upper
// 8 bits only. Sticks: a value of -25..25 reads as zero. Pedals: the raw value
// less 4096, over 256; below 25.6 reads as zero, so a pedal starts to count
// at raw 10752. The aiming lever has no deadzone.
//-----------------------------------------------------------------------------
static int  StickValue( SHORT raw )   { return (signed char)( (WORD)raw >> 8 ); }
static int  SightYValue( SHORT raw )  { return (signed char)( ( 0xFFFF - (WORD)raw ) >> 8 ); }
static BOOL StickActive( int v )      { return v >= 26 || v <= -26; }
static int  ByteValue( WORD raw )     { return raw >> 8; }
static const WORD PEDAL_ACTIVE_RAW = 10752;
static const WORD PEDAL_GAME_OFFSET = 4096;          // the game subtracts this first
// The pedal as Steel Battalion reads it: (raw - 4096) / 256, 0 below 26, so 0 or 26..239.
static int  PedalGameValue( WORD raw )
{
    int v = raw > PEDAL_GAME_OFFSET ? ( raw - PEDAL_GAME_OFFSET ) >> 8 : 0;
    return v < 26 ? 0 : v;
}
static const FLOAT STICK_DEADZONE  = 25.6f / 128.0f;     // of full deflection

//-----------------------------------------------------------------------------
// Light test: the lights in banks (the panel's groups), then one at a time.
//-----------------------------------------------------------------------------
enum { LIGHTS_FOLLOW, LIGHTS_BANKS, LIGHTS_SINGLE };
static const FLOAT LIGHT_BANK_TIME   = 0.6f;
static const FLOAT LIGHT_SINGLE_TIME = 0.15f;

static const int g_Bank0[] = { XINPUT_SB_LIGHT_EJECT, XINPUT_SB_LIGHT_COCKPIT_HATCH,
                               XINPUT_SB_LIGHT_IGNITION, XINPUT_SB_LIGHT_START, 0 };
static const int g_Bank1[] = { XINPUT_SB_LIGHT_OPEN_CLOSE, XINPUT_SB_LIGHT_MAP_ZOOM_IN_OUT,
                               XINPUT_SB_LIGHT_MODE_SELECT, XINPUT_SB_LIGHT_SUB_MONITOR_MODE_SELECT,
                               XINPUT_SB_LIGHT_MAIN_MONITOR_ZOOM_IN, XINPUT_SB_LIGHT_MAIN_MONITOR_ZOOM_OUT, 0 };
static const int g_Bank2[] = { XINPUT_SB_LIGHT_F1, XINPUT_SB_LIGHT_F2, XINPUT_SB_LIGHT_F3,
                               XINPUT_SB_LIGHT_TANK_DETACH, XINPUT_SB_LIGHT_OVERRIDE, XINPUT_SB_LIGHT_NIGHT_SCOPE,
                               XINPUT_SB_LIGHT_FSS, XINPUT_SB_LIGHT_MANIPULATOR, XINPUT_SB_LIGHT_LINE_COLOR_CHANGE, 0 };
static const int g_Bank3[] = { XINPUT_SB_LIGHT_WASHING, XINPUT_SB_LIGHT_EXTINGUISHER, XINPUT_SB_LIGHT_CHAFF,
                               XINPUT_SB_LIGHT_MAIN_WEAPON_CONTROL, XINPUT_SB_LIGHT_SUB_WEAPON_CONTROL,
                               XINPUT_SB_LIGHT_MAGAZINE_CHANGE, 0 };
static const int g_Bank4[] = { XINPUT_SB_LIGHT_COMM1, XINPUT_SB_LIGHT_COMM2, XINPUT_SB_LIGHT_COMM3,
                               XINPUT_SB_LIGHT_COMM4, XINPUT_SB_LIGHT_COMM5, 0 };
static const int g_Bank5[] = { XINPUT_SB_LIGHT_GEAR_R, XINPUT_SB_LIGHT_GEAR_N, XINPUT_SB_LIGHT_GEAR_1,
                               XINPUT_SB_LIGHT_GEAR_1 + 1, XINPUT_SB_LIGHT_GEAR_1 + 2,
                               XINPUT_SB_LIGHT_GEAR_1 + 3, XINPUT_SB_LIGHT_GEAR_5, 0 };
static const int* const g_Banks[] = { g_Bank0, g_Bank1, g_Bank2, g_Bank3, g_Bank4, g_Bank5 };
static const WCHAR* const g_strBanks[] = { L"start-up", L"monitors", L"function keys",
                                           L"weapon controls", L"comms", L"gears" };
static const int NUM_BANKS = sizeof(g_Banks) / sizeof(g_Banks[0]);

// Every light in panel order, for one at a time (light 34 does not exist).
static int SingleLight( int iStep )
{
    int n = XINPUT_SB_LIGHT_FIRST + iStep;
    return n >= 34 ? n + 1 : n;
}
static const int NUM_SINGLE = XINPUT_SB_LIGHT_LAST - XINPUT_SB_LIGHT_FIRST;   // 37 lights




//-----------------------------------------------------------------------------
// One controller port
//-----------------------------------------------------------------------------
struct SBCPORT
{
    HANDLE                        hDevice;
    DWORD                         dwPacket;
    XINPUT_STEEL_BATTALION        State;
    XINPUT_FEEDBACK               Feedback;   // must stay put while a send is pending
    BOOL                          bPending;
    XINPUT_STEEL_BATTALION_LIGHTS Sent;       // what the lights show now
    BOOL                          bOgxGear;   // gear values 7..13 seen (OGX-Mini's emulation)
};




//-----------------------------------------------------------------------------
// Drawing
//-----------------------------------------------------------------------------
struct TLVERTEX
{
    FLOAT x, y, z, rhw;
    DWORD color;
};
#define FVF_TLVERTEX ( D3DFVF_XYZRHW | D3DFVF_DIFFUSE )

// Text is queued while the shapes are drawn, then drawn in one font batch.
struct QUEUEDTEXT
{
    FLOAT x, y, fScaleX, fScaleY;
    DWORD dwColor, dwFlags;
    BOOL  bBig;
    WCHAR str[96];
};
static const int MAX_TEXT = 240;

static const DWORD COLOR_PANEL     = 0xc0182030;
static const DWORD COLOR_BUTTON    = 0xff2c3646;
static const DWORD COLOR_PRESSED   = 0xffffa020;
static const DWORD COLOR_LABEL     = 0xffd8e0ec;
static const DWORD COLOR_DIM       = 0xff8090a8;
static const DWORD COLOR_HEADING   = 0xff70a0e0;
static const DWORD COLOR_ACCENT    = 0xff40d0ff;
static const DWORD COLOR_ACTIVE    = 0xff50e070;   // outside the deadzone
static const DWORD COLOR_GAME      = 0xffffd020;   // the pedal as the game reads it
static const DWORD COLOR_DEAD      = 0xff6c7c94;   // inside the deadzone
static const DWORD COLOR_DEADBAND  = 0xff222c3c;   // the deadzone's area
static const DWORD COLOR_RAW       = 0xff70809a;   // small raw values

// The lights that are red on the controller; the rest are green.
static BOOL RedLight( int n )
{
    return ( n >= XINPUT_SB_LIGHT_COMM1 && n <= XINPUT_SB_LIGHT_COMM5 ) ||
           n == XINPUT_SB_LIGHT_START || n == XINPUT_SB_LIGHT_EJECT || n == XINPUT_SB_LIGHT_GEAR_R;
}

static DWORD LightColor( int iLevel, BOOL bRed )   // a light's glow, 0..15
{
    DWORD v = 0x30 + iLevel * 13, w = 0x20 + iLevel * 4;
    return bRed ? ( 0xff000000 | ( v << 16 ) | ( w << 8 ) | w )
                : ( 0xff000000 | ( w << 16 ) | ( v << 8 ) | w );
}




//-----------------------------------------------------------------------------
// Application
//-----------------------------------------------------------------------------
class CXBoxSample : public CXBApplication
{
    CXBFont    m_Font16;
    CXBFont    m_Font12;

    SBCPORT    m_Ports[4];
    int        m_iLightMode;     // LIGHTS_*
    BOOL       m_bLightOnce;     // run the banks once, then follow (at connect)
    FLOAT      m_fLightTime;

    // View: layout coordinates (640 or 854 wide, 480 high) to the back buffer,
    // and the block being drawn (its origin and scale in layout coordinates).
    BOOL       m_bWide;
    FLOAT      m_fW;             // layout width
    FLOAT      m_fSX, m_fSY;     // layout to screen
    FLOAT      m_fBX, m_fBY, m_fBS;
    FLOAT      PX( FLOAT x ) { return ( m_fBX + x * m_fBS ) * m_fSX; }
    FLOAT      PY( FLOAT y ) { return ( m_fBY + y * m_fBS ) * m_fSY; }
    VOID       SetBlock( FLOAT x, FLOAT y, FLOAT s ) { m_fBX = x; m_fBY = y; m_fBS = s; }
    BOOL       m_bDemo;
    BOOL       m_bOgxGear;      // the shown controller sends OGX-Mini gear values
    XINPUT_STEEL_BATTALION m_DemoState;
    FLOAT      m_fStartHeld, m_fEjectHeld, m_fPadExitHeld;
    WCHAR      m_strEvent[96];
    XINPUT_STEEL_BATTALION m_LastShown;

    QUEUEDTEXT m_Text[MAX_TEXT];
    int        m_nText;

    XDEVICE_PREALLOC_TYPE m_DeviceTypes[2];

    // Diagnostics for the "Connect a controller" screen: what the USB stack
    // has reported for Steel Battalion controllers since start-up.
    DWORD      m_dwSBMask;          // ports with a controller, per XGetDevices / XGetDeviceChanges
    DWORD      m_dwSBInserts;
    DWORD      m_dwSBRemoves;
    DWORD      m_dwOpenError;       // last XInputOpen failure (GetLastError), 0 = none
    int        m_iOpenErrorPort;

    VOID   OpenPort( int iPort );
    VOID   ClosePort( int iPort );
    VOID   UpdatePort( int iPort );
    VOID   SendLights( int iPort, const XINPUT_STEEL_BATTALION_LIGHTS* pWant );
    VOID   UpdateDemo();
    VOID   ExitToDashboard();
    int    ActivePort();
    VOID   ChooseVideoMode();
    VOID   TestLights( XINPUT_STEEL_BATTALION_LIGHTS* pLights );
    VOID   StartLightMode( int iMode, BOOL bOnce );
    VOID   DrawDeadzoneBar( FLOAT x0, FLOAT y0, FLOAT x1, FLOAT y1, FLOAT f, BOOL bActive );
    VOID   DrawPedal( FLOAT x0, FLOAT y0, const WCHAR* strName, WORD wRaw );

    VOID   Text( FLOAT x, FLOAT y, DWORD dwColor, const WCHAR* str, DWORD dwFlags = 0, FLOAT fScale = 1.0f );
    VOID   FitText( FLOAT x0, FLOAT y0, FLOAT x1, FLOAT y1, DWORD dwColor, const WCHAR* str );
    VOID   DrawQuad( FLOAT x0, FLOAT y0, FLOAT x1, FLOAT y1, DWORD dwColor );
    VOID   DrawFrame( FLOAT x0, FLOAT y0, FLOAT x1, FLOAT y1, FLOAT t, DWORD dwColor );
    VOID   DrawLine( FLOAT x0, FLOAT y0, FLOAT x1, FLOAT y1, FLOAT w, DWORD dwColor );
    VOID   DrawDisc( FLOAT cx, FLOAT cy, FLOAT r, DWORD dwColor );
    VOID   DrawPanel( FLOAT x0, FLOAT y0, FLOAT x1, FLOAT y1, const WCHAR* strTitle );
    VOID   DrawButton( const PANELBUTTON& b, BOOL bDown, int iLevel, BOOL bRed );
    VOID   DrawBlockButtons( int iBlock, const XINPUT_STEEL_BATTALION* pSB, const XINPUT_STEEL_BATTALION_LIGHTS* pLights );
    VOID   DrawLeftBlock( const XINPUT_STEEL_BATTALION* pSB, const XINPUT_STEEL_BATTALION_LIGHTS* pLights );
    VOID   DrawCentreBlock( const XINPUT_STEEL_BATTALION* pSB, const XINPUT_STEEL_BATTALION_LIGHTS* pLights );
    VOID   DrawRightBlock( const XINPUT_STEEL_BATTALION* pSB, const XINPUT_STEEL_BATTALION_LIGHTS* pLights );
    VOID   DrawStick( FLOAT x0, FLOAT y0, FLOAT x1, FLOAT y1, FLOAT fx, FLOAT fy, BOOL bPressed,
                      FLOAT fDead, DWORD dwDot );
    FLOAT  DrawController( const XINPUT_STEEL_BATTALION* pSB, const XINPUT_STEEL_BATTALION_LIGHTS* pLights );

public:
    HRESULT Initialize();
    HRESULT FrameMove();
    HRESULT Render();

    CXBoxSample();
};




VOID __cdecl main()
{
    static CXBoxSample xbApp;   // large (queued text): keep it off the 64 KB stack
    if( FAILED( xbApp.Create() ) )
    {
        printf( "SBCT FAIL could not create the application\n" );
        return;
    }
    xbApp.Run();
}




CXBoxSample::CXBoxSample()
            :CXBApplication()
{
    ZeroMemory( m_Ports, sizeof(m_Ports) );
    m_iLightMode   = LIGHTS_FOLLOW;
    m_bLightOnce   = FALSE;
    m_fLightTime   = 0.0f;
    m_bDemo        = FALSE;
    ZeroMemory( &m_DemoState, sizeof(m_DemoState) );
    ZeroMemory( &m_LastShown, sizeof(m_LastShown) );
    m_fStartHeld   = 0.0f;
    m_fEjectHeld   = 0.0f;
    m_fPadExitHeld = 0.0f;
    m_strEvent[0]  = L'\0';
    m_nText        = 0;
    m_bOgxGear     = FALSE;
    m_dwSBMask       = 0;
    m_dwSBInserts    = 0;
    m_dwSBRemoves    = 0;
    m_dwOpenError    = 0;
    m_iOpenErrorPort = -1;

    // One Steel Battalion handle per port (the default is one in all).
    m_DeviceTypes[0].DeviceType = XDEVICE_TYPE_GAMEPAD;
    m_DeviceTypes[0].dwPreallocCount = 4;
    m_DeviceTypes[1].DeviceType = XDEVICE_TYPE_STEEL_BATTALION;
    m_DeviceTypes[1].dwPreallocCount = 4;
    m_InputDeviceTypes      = m_DeviceTypes;
    m_dwNumInputDeviceTypes = 2;

    ChooseVideoMode();
}

// The mode the console's video settings allow: 720p on an HDTV (or VGA) pack
// when 720p is ticked, else 640x480, progressive when 480p is ticked. 720p is
// always 16:9; 640x480 is 16:9 (anamorphic) when widescreen is set.
VOID CXBoxSample::ChooseVideoMode()
{
    DWORD dwFlags = XGetVideoFlags();
    DWORD dwPack  = XGetAVPack();
    BOOL  bHD     = ( dwPack == XC_AV_PACK_HDTV || dwPack == XC_AV_PACK_VGA );
    // Test builds can force a mode (xemu's settings allow 720p).
#ifdef SBCT_FORCE_43_480
    bHD = FALSE; dwFlags = 0;
#endif
#ifdef SBCT_FORCE_720P
    bHD = TRUE; dwFlags |= XC_VIDEO_FLAGS_HDTV_720p;
#endif
#ifdef SBCT_FORCE_WIDE480
    bHD = FALSE; dwFlags = XC_VIDEO_FLAGS_WIDESCREEN;
#endif
    if( bHD && ( dwFlags & XC_VIDEO_FLAGS_HDTV_720p ) )
    {
        m_d3dpp.BackBufferWidth  = 1280;
        m_d3dpp.BackBufferHeight = 720;
        m_d3dpp.Flags = D3DPRESENTFLAG_PROGRESSIVE | D3DPRESENTFLAG_WIDESCREEN;
        m_bWide = TRUE;
        m_fSX = m_fSY = 1.5f;                   // 854 x 480 layout -> 1280 x 720
    }
    else
    {
        m_d3dpp.BackBufferWidth  = 640;
        m_d3dpp.BackBufferHeight = 480;
        m_d3dpp.Flags = ( bHD && ( dwFlags & XC_VIDEO_FLAGS_HDTV_480p ) ) ? D3DPRESENTFLAG_PROGRESSIVE
                                                                           : D3DPRESENTFLAG_INTERLACED;
        m_bWide = ( dwFlags & XC_VIDEO_FLAGS_WIDESCREEN ) != 0;
        if( m_bWide )
            m_d3dpp.Flags |= D3DPRESENTFLAG_WIDESCREEN;
        m_fSX = m_bWide ? 640.0f / 854.0f : 1.0f;   // 854 x 480 layout squeezed into 640
        m_fSY = 1.0f;
    }
    m_fW = m_bWide ? 854.0f : 640.0f;
    SetBlock( 0.0f, 0.0f, 1.0f );
    printf( "SBCT video %lux%lu%s (pack %lu, flags 0x%02lx)\n", (unsigned long)m_d3dpp.BackBufferWidth,
            (unsigned long)m_d3dpp.BackBufferHeight, m_bWide ? " wide" : "", dwPack, dwFlags );
}




HRESULT CXBoxSample::Initialize()
{
    if( FAILED( m_Font16.Create( "Font16.xpr" ) ) )
        return XBAPPERR_MEDIANOTFOUND;
    if( FAILED( m_Font12.Create( "Font12.xpr" ) ) )
        return XBAPPERR_MEDIANOTFOUND;

    DWORD dwDevices = XGetDevices( XDEVICE_TYPE_STEEL_BATTALION );
    m_dwSBMask = dwDevices;
    printf( "SBCT start devices 0x%lx\n", dwDevices );
    for( int i = 0; i < 4; i++ )
        if( dwDevices & ( 1 << i ) )
            OpenPort( i );

    printf( "SBCT build %ls\n", SBCT_BUILD_LABEL );
    printf( "SBCT READY\n" );
    printf( "SBCT SCREEN main\n" );
    return S_OK;
}




//-----------------------------------------------------------------------------
// Devices
//-----------------------------------------------------------------------------
// "none", or the port numbers in a device mask, e.g. "ports 1 3".
static VOID PortList( WCHAR* str, DWORD dwMask )
{
    if( !( dwMask & 0xF ) ) { wcscpy( str, L"none" ); return; }
    wcscpy( str, L"port" );
    if( dwMask & ( dwMask - 1 ) & 0xF ) wcscat( str, L"s" );
    for( int i = 0; i < 4; i++ )
        if( dwMask & ( 1 << i ) ) { WCHAR n[4]; swprintf( n, L" %d", i + 1 ); wcscat( str, n ); }
}

VOID CXBoxSample::OpenPort( int iPort )
{
    SBCPORT* p = &m_Ports[iPort];
    if( p->hDevice )
        return;
    ZeroMemory( p, sizeof(*p) );
    p->hDevice = XInputOpen( XDEVICE_TYPE_STEEL_BATTALION, iPort, XDEVICE_NO_SLOT, NULL );
    if( !p->hDevice )
    {
        m_dwOpenError    = GetLastError();
        m_iOpenErrorPort = iPort;
        printf( "SBCT device open failed %d (error %lu)\n", iPort + 1, m_dwOpenError );
        swprintf( m_strEvent, L"Port %d: could not open the controller", iPort + 1 );
        return;
    }
    XINPUT_CAPABILITIES caps;
    ZeroMemory( &caps, sizeof(caps) );
    XInputGetCapabilities( p->hDevice, &caps );
    printf( "SBCT device connected %d (subtype 0x%02x)\n", iPort + 1, caps.SubType );
    swprintf( m_strEvent, L"Controller connected on port %d", iPort + 1 );
    for( int i = 0; i < 20; i++ )
        p->Sent.bLights[i] = 0xff;      // unknown: send on the first frame
    StartLightMode( LIGHTS_BANKS, TRUE );   // the banks once, as a greeting
    if( m_bDemo )
    {
        m_bDemo = FALSE;
        printf( "SBCT demo off\n" );
    }
}

VOID CXBoxSample::ClosePort( int iPort )
{
    SBCPORT* p = &m_Ports[iPort];
    if( !p->hDevice )
        return;
    XInputClose( p->hDevice );          // also completes a pending light packet
    p->hDevice = NULL;
    printf( "SBCT device removed %d\n", iPort + 1 );
    swprintf( m_strEvent, L"Controller removed from port %d", iPort + 1 );
}

int CXBoxSample::ActivePort()
{
    for( int i = 0; i < 4; i++ )
        if( m_Ports[i].hDevice )
            return i;
    return -1;
}

// Send the lights if they changed and the last packet has finished.
VOID CXBoxSample::SendLights( int iPort, const XINPUT_STEEL_BATTALION_LIGHTS* pWant )
{
    SBCPORT* p = &m_Ports[iPort];
    if( p->bPending )
    {
        if( p->Feedback.Header.dwStatus == ERROR_IO_PENDING )
            return;
        p->bPending = FALSE;
        if( p->Feedback.Header.dwStatus != ERROR_SUCCESS )
            printf( "SBCT lights failed %d (status %lu)\n", iPort + 1, p->Feedback.Header.dwStatus );
    }
    if( !memcmp( pWant, &p->Sent, sizeof(*pWant) ) )
        return;
    ZeroMemory( &p->Feedback, sizeof(p->Feedback) );
    p->Feedback.SteelBattalionLights = *pWant;
    p->Sent = *pWant;
    DWORD dwResult = XInputSetState( p->hDevice, &p->Feedback );
    if( dwResult == ERROR_IO_PENDING )
        p->bPending = TRUE;
    else if( dwResult != ERROR_SUCCESS )
        printf( "SBCT XInputSetState %d returned %lu\n", iPort + 1, dwResult );
}

VOID CXBoxSample::UpdatePort( int iPort )
{
    SBCPORT* p = &m_Ports[iPort];
    XINPUT_STATE st;
    ZeroMemory( &st, sizeof(st) );
    if( XInputGetState( p->hDevice, &st ) != ERROR_SUCCESS )
        return;
    p->State = st.SteelBattalion;

    // OGX-Mini's Steel Battalion emulation sends the gear as R = 7, N = 8, 1..5 = 9..13;
    // the real controller sends -2, -1, 1..5 (0 between gears). Show OGX-Mini's too,
    // and say so on screen.
    CHAR g = p->State.cGearLever;
    if( g >= 7 && g <= 13 )
    {
        if( !p->bOgxGear )
            printf( "SBCT ogx gear values\n" );
        p->bOgxGear = TRUE;
        p->State.cGearLever = ( g == 7 ) ? XINPUT_SB_GEAR_R : ( g == 8 ) ? XINPUT_SB_GEAR_N : (CHAR)( g - 8 );
    }

    // Note the button that changed, for the line along the bottom.
    if( st.dwPacketNumber != p->dwPacket )
    {
        p->dwPacket = st.dwPacketNumber;
        for( int b = 0; b < XINPUT_SB_BUTTON_COUNT; b++ )
        {
            int iNow = XINPUT_SB_BUTTON_DOWN( &p->State, b );
            if( iNow != XINPUT_SB_BUTTON_DOWN( &m_LastShown, b ) )
            {
                swprintf( m_strEvent, L"%ls %ls", g_strButtonNames[b],
                          b >= XINPUT_SB_TOGGLE_FILT_CONTROL_SYSTEM ? ( iNow ? L"on" : L"off" )
                                                                    : ( iNow ? L"pressed" : L"released" ) );
                printf( "SBCT button %d %s\n", b, iNow ? "down" : "up" );
            }
        }
        if( p->State.cGearLever != m_LastShown.cGearLever )
            printf( "SBCT gear %d\n", p->State.cGearLever );
        m_LastShown = p->State;
    }

    XINPUT_STEEL_BATTALION_LIGHTS want;
    if( m_iLightMode != LIGHTS_FOLLOW )
        TestLights( &want );
    else
        LightsFromState( &p->State, &want );
    SendLights( iPort, &want );
}

VOID CXBoxSample::StartLightMode( int iMode, BOOL bOnce )
{
    m_iLightMode = iMode;
    m_bLightOnce = bOnce;
    m_fLightTime = 0.0f;
    static const char* names[] = { "off", "banks", "single" };
    printf( "SBCT light test %s\n", names[iMode] );
}

// The light test pattern at m_fLightTime: one bank, or one light, fully on.
VOID CXBoxSample::TestLights( XINPUT_STEEL_BATTALION_LIGHTS* pLights )
{
    ZeroMemory( pLights, sizeof(*pLights) );
    if( m_iLightMode == LIGHTS_BANKS )
    {
        const int* pBank = g_Banks[(int)( m_fLightTime / LIGHT_BANK_TIME ) % NUM_BANKS];
        for( ; *pBank; pBank++ )
            XINPUT_SB_SET_LIGHT( pLights, *pBank, 15 );
    }
    else if( m_iLightMode == LIGHTS_SINGLE )
    {
        XINPUT_SB_SET_LIGHT( pLights, SingleLight( (int)( m_fLightTime / LIGHT_SINGLE_TIME ) % NUM_SINGLE ), 15 );
    }
}

// Made-up reports: every control moves, and the buttons light one at a time.
VOID CXBoxSample::UpdateDemo()
{
    FLOAT t = m_fAppTime;
    XINPUT_STEEL_BATTALION* s = &m_DemoState;
    ZeroMemory( s, sizeof(*s) );

    int iButton = (int)( t * 3.0f ) % XINPUT_SB_BUTTON_COUNT;
    s->wButtons[iButton >> 4] |= (WORD)( 1 << ( iButton & 15 ) );
    int iToggles = (int)( t * 0.5f ) % 32;
    for( int i = 0; i < 5; i++ )
        if( iToggles & ( 1 << i ) )
        {
            int b = XINPUT_SB_TOGGLE_FILT_CONTROL_SYSTEM + i;
            s->wButtons[b >> 4] |= (WORD)( 1 << ( b & 15 ) );
        }

    s->wAimingX       = (WORD)( 32768 + 30000 * sinf( t * 0.9f ) );
    s->wAimingY       = (WORD)( 32768 + 30000 * sinf( t * 1.3f ) );
    s->sRotationLever = (SHORT)( 30000 * sinf( t * 0.7f ) );
    s->sSightChangeX  = (SHORT)( 30000 * cosf( t * 1.7f ) );
    s->sSightChangeY  = (SHORT)( 30000 * sinf( t * 1.7f ) );
    s->wLeftPedal     = (WORD)( 32767 + 32767 * sinf( t * 1.1f ) );
    s->wMiddlePedal   = (WORD)( 32767 + 32767 * sinf( t * 1.5f + 1.0f ) );
    s->wRightPedal    = (WORD)( 32767 + 32767 * sinf( t * 0.8f + 2.0f ) );
    s->bTunerDial     = (BYTE)( (int)( t * 2.0f ) % 16 );
    static const CHAR gears[] = { -2, -1, 0, 1, 0, 2, 0, 3, 0, 4, 0, 5 };
    s->cGearLever     = gears[(int)( t * 1.2f ) % sizeof(gears)];

    swprintf( m_strEvent, L"Demo: %ls", g_strButtonNames[iButton] );
}

VOID CXBoxSample::ExitToDashboard()
{
    printf( "SBCT exit\n" );
    for( int i = 0; i < 4; i++ )
        ClosePort( i );
    LD_LAUNCH_DASHBOARD LaunchData = { XLD_LAUNCH_DASHBOARD_MAIN_MENU };
    XLaunchNewImage( NULL, (LAUNCH_DATA*)&LaunchData );
}




HRESULT CXBoxSample::FrameMove()
{
    DWORD dwInsert, dwRemove;
    if( XGetDeviceChanges( XDEVICE_TYPE_STEEL_BATTALION, &dwInsert, &dwRemove ) )
    {
        m_dwSBMask = ( m_dwSBMask & ~dwRemove ) | dwInsert;
        printf( "SBCT changes insert 0x%lx remove 0x%lx\n", dwInsert, dwRemove );
        for( int i = 0; i < 4; i++ )
        {
            if( dwInsert & ( 1 << i ) ) m_dwSBInserts++;
            if( dwRemove & ( 1 << i ) ) m_dwSBRemoves++;
            if( dwRemove & ( 1 << i ) ) ClosePort( i );
            if( dwInsert & ( 1 << i ) ) OpenPort( i );
        }
    }
    for( int i = 0; i < 4; i++ )
        if( m_Ports[i].hDevice )
            UpdatePort( i );

    int iPort = ActivePort();
    XBGAMEPAD* pPad = &m_DefaultGamepad;

    // Demo mode: A on a gamepad while no controller is connected.
    if( iPort < 0 && pPad->bPressedAnalogButtons[XINPUT_GAMEPAD_A] )
    {
        m_bDemo = !m_bDemo;
        printf( "SBCT demo %s\n", m_bDemo ? "on" : "off" );
        m_strEvent[0] = L'\0';
    }
    if( m_bDemo )
        UpdateDemo();

    // Light test timer: the banks run once at connect, the chosen mode loops.
    if( m_iLightMode != LIGHTS_FOLLOW )
    {
        m_fLightTime += m_fElapsedTime;
        if( m_bLightOnce && m_fLightTime >= LIGHT_BANK_TIME * NUM_BANKS )
            StartLightMode( LIGHTS_FOLLOW, FALSE );
    }

    // Light test: START held 2 s, or X on a gamepad, steps through
    // banks -> one at a time -> following the buttons.
    BOOL bTest = ( iPort >= 0 || m_bDemo ) && pPad->bPressedAnalogButtons[XINPUT_GAMEPAD_X];
    if( iPort >= 0 )
    {
        const XINPUT_STEEL_BATTALION* pSB = &m_Ports[iPort].State;
        m_fStartHeld = XINPUT_SB_BUTTON_DOWN( pSB, XINPUT_SB_BUTTON_START ) ? m_fStartHeld + m_fElapsedTime : 0.0f;
        if( m_fStartHeld >= 2.0f )
        {
            bTest = TRUE;
            m_fStartHeld = -1000.0f;    // once per hold
        }

        // Exit: EJECT held 2 s.
        m_fEjectHeld = XINPUT_SB_BUTTON_DOWN( pSB, XINPUT_SB_BUTTON_EJECT ) ? m_fEjectHeld + m_fElapsedTime : 0.0f;
        if( m_fEjectHeld >= 2.0f )
            ExitToDashboard();
    }
    else
    {
        m_fStartHeld = 0.0f;
        m_fEjectHeld = 0.0f;
    }
    if( bTest )
    {
        int iMode = ( m_iLightMode == LIGHTS_FOLLOW || m_bLightOnce ) ? LIGHTS_BANKS
                  : ( m_iLightMode == LIGHTS_BANKS ) ? LIGHTS_SINGLE : LIGHTS_FOLLOW;
        StartLightMode( iMode, FALSE );
    }

    // Exit: LT + RT + BACK on any pad for 1 s.
    BOOL bCombo = pPad->bAnalogButtons[XINPUT_GAMEPAD_LEFT_TRIGGER]  > 32 &&
                  pPad->bAnalogButtons[XINPUT_GAMEPAD_RIGHT_TRIGGER] > 32 &&
                  ( pPad->wButtons & XINPUT_GAMEPAD_BACK );
    m_fPadExitHeld = bCombo ? m_fPadExitHeld + m_fElapsedTime : 0.0f;
    if( m_fPadExitHeld >= 1.0f )
        ExitToDashboard();

    return S_OK;
}




//-----------------------------------------------------------------------------
// Drawing helpers
//-----------------------------------------------------------------------------
VOID CXBoxSample::Text( FLOAT x, FLOAT y, DWORD dwColor, const WCHAR* str, DWORD dwFlags, FLOAT fScale )
{
    if( m_nText >= MAX_TEXT )
        return;
    QUEUEDTEXT* t = &m_Text[m_nText++];
    t->x = PX( x ); t->y = PY( y );
    t->fScaleX = fScale * m_fBS * m_fSX; t->fScaleY = fScale * m_fBS * m_fSY;
    t->dwColor = dwColor; t->dwFlags = dwFlags;
    t->bBig = FALSE;
    wcsncpy( t->str, str, 95 );
    t->str[95] = L'\0';
}

// Centres a label in a box, shrinking it to fit; long labels split onto two lines.
VOID CXBoxSample::FitText( FLOAT x0, FLOAT y0, FLOAT x1, FLOAT y1, DWORD dwColor, const WCHAR* str )
{
    FLOAT fW, fH;
    FLOAT fBoxW = x1 - x0 - 4.0f, fBoxH = y1 - y0 - 2.0f;
    FLOAT cx = ( x0 + x1 ) / 2.0f;
    m_Font12.GetTextExtent( str, &fW, &fH );
    FLOAT fScale = 0.75f;
    if( fW * fScale <= fBoxW )
    {
        Text( cx, ( y0 + y1 ) / 2.0f - fH * fScale / 2.0f, dwColor, str, XBFONT_CENTER_X, fScale );
        return;
    }
    // Two lines, split at the break nearest the middle: a space (dropped),
    // or after a '-' or '/' (kept on the first line).
    int iSplit = -1;
    int iLen = (int)wcslen( str );
    for( int i = 1; i < iLen - 1; i++ )
        if( ( str[i] == L' ' || str[i] == L'-' || str[i] == L'/' ) &&
            ( iSplit < 0 || abs( i - iLen / 2 ) < abs( iSplit - iLen / 2 ) ) )
            iSplit = i;
    WCHAR a[64], b[64];
    if( iSplit > 0 && iLen < 63 && fBoxH >= 20.0f )
    {
        BOOL bSpace = ( str[iSplit] == L' ' );
        int n = bSpace ? iSplit : iSplit + 1;
        wcsncpy( a, str, n ); a[n] = L'\0';
        wcscpy( b, str + iSplit + 1 );
        FLOAT fWa, fWb;
        m_Font12.GetTextExtent( a, &fWa, &fH );
        m_Font12.GetTextExtent( b, &fWb, &fH );
        FLOAT fMax = fWa > fWb ? fWa : fWb;
        fScale = 0.7f;
        if( fMax * fScale > fBoxW ) fScale = fBoxW / fMax;
        FLOAT fLine = fH * fScale * 0.85f;
        FLOAT y = ( y0 + y1 ) / 2.0f - fLine;
        Text( cx, y, dwColor, a, XBFONT_CENTER_X, fScale );
        Text( cx, y + fLine, dwColor, b, XBFONT_CENTER_X, fScale );
        return;
    }
    fScale = fBoxW / fW;
    Text( cx, ( y0 + y1 ) / 2.0f - fH * fScale / 2.0f, dwColor, str, XBFONT_CENTER_X, fScale );
}

VOID CXBoxSample::DrawQuad( FLOAT x0, FLOAT y0, FLOAT x1, FLOAT y1, DWORD dwColor )
{
    x0 = PX( x0 ); x1 = PX( x1 ); y0 = PY( y0 ); y1 = PY( y1 );
    TLVERTEX v[4] =
    {
        { x0, y0, 0.0f, 1.0f, dwColor },
        { x1, y0, 0.0f, 1.0f, dwColor },
        { x0, y1, 0.0f, 1.0f, dwColor },
        { x1, y1, 0.0f, 1.0f, dwColor },
    };
    m_pd3dDevice->DrawPrimitiveUP( D3DPT_TRIANGLESTRIP, 2, v, sizeof(TLVERTEX) );
}

// A frame t thick, never thinner than one screen pixel.
VOID CXBoxSample::DrawFrame( FLOAT x0, FLOAT y0, FLOAT x1, FLOAT y1, FLOAT t, DWORD dwColor )
{
    FLOAT tx = t, ty = t;
    if( tx * m_fBS * m_fSX < 1.0f ) tx = 1.0f / ( m_fBS * m_fSX );
    if( ty * m_fBS * m_fSY < 1.0f ) ty = 1.0f / ( m_fBS * m_fSY );
    DrawQuad( x0, y0, x1, y0 + ty, dwColor );
    DrawQuad( x0, y1 - ty, x1, y1, dwColor );
    DrawQuad( x0, y0 + ty, x0 + tx, y1 - ty, dwColor );
    DrawQuad( x1 - tx, y0 + ty, x1, y1 - ty, dwColor );
}

VOID CXBoxSample::DrawLine( FLOAT x0, FLOAT y0, FLOAT x1, FLOAT y1, FLOAT w, DWORD dwColor )
{
    x0 = PX( x0 ); x1 = PX( x1 ); y0 = PY( y0 ); y1 = PY( y1 );
    w *= m_fBS * m_fSY;
    FLOAT dx = x1 - x0, dy = y1 - y0;
    FLOAT len = sqrtf( dx * dx + dy * dy );
    if( len < 0.001f )
        return;
    FLOAT nx = -dy / len * w / 2.0f, ny = dx / len * w / 2.0f;
    TLVERTEX v[4] =
    {
        { x0 + nx, y0 + ny, 0.0f, 1.0f, dwColor },
        { x1 + nx, y1 + ny, 0.0f, 1.0f, dwColor },
        { x0 - nx, y0 - ny, 0.0f, 1.0f, dwColor },
        { x1 - nx, y1 - ny, 0.0f, 1.0f, dwColor },
    };
    m_pd3dDevice->DrawPrimitiveUP( D3DPT_TRIANGLESTRIP, 2, v, sizeof(TLVERTEX) );
}

VOID CXBoxSample::DrawDisc( FLOAT cx, FLOAT cy, FLOAT r, DWORD dwColor )
{
    FLOAT rx = r * m_fBS * m_fSX, ry = r * m_fBS * m_fSY;
    cx = PX( cx ); cy = PY( cy );
    TLVERTEX v[26];
    v[0].x = cx; v[0].y = cy; v[0].z = 0.0f; v[0].rhw = 1.0f; v[0].color = dwColor;
    for( int i = 0; i <= 24; i++ )
    {
        FLOAT a = i * ( 2.0f * D3DX_PI / 24.0f );
        v[i + 1].x = cx + rx * cosf( a );
        v[i + 1].y = cy + ry * sinf( a );
        v[i + 1].z = 0.0f; v[i + 1].rhw = 1.0f; v[i + 1].color = dwColor;
    }
    m_pd3dDevice->DrawPrimitiveUP( D3DPT_TRIANGLEFAN, 24, v, sizeof(TLVERTEX) );
}

VOID CXBoxSample::DrawPanel( FLOAT x0, FLOAT y0, FLOAT x1, FLOAT y1, const WCHAR* strTitle )
{
    DrawQuad( x0, y0, x1, y1, COLOR_PANEL );
    DrawFrame( x0, y0, x1, y1, 1.0f, 0xff34445c );
    if( strTitle )
        Text( x0 + 6.0f, y0 - 13.0f, COLOR_HEADING, strTitle, 0, 0.75f );
}

VOID CXBoxSample::DrawButton( const PANELBUTTON& b, BOOL bDown, int iLevel, BOOL bRed )
{
    // The frame glows with the button's light, in the light's colour.
    DWORD dwFrame = iLevel > 0 ? LightColor( iLevel, bRed ) : 0xff485870;
    DrawQuad( b.x0, b.y0, b.x1, b.y1, bDown ? COLOR_PRESSED : COLOR_BUTTON );
    DrawFrame( b.x0, b.y0, b.x1, b.y1, iLevel > 0 ? 2.5f : 1.0f, dwFrame );
    FitText( b.x0, b.y0, b.x1, b.y1, bDown ? 0xff101010 : COLOR_LABEL, b.strLabel );
}

// A square with crosshairs and a dot at (fx, fy), each -1..1. fDead > 0 shades
// the deadzone (a square: the games check each axis on its own).
VOID CXBoxSample::DrawStick( FLOAT x0, FLOAT y0, FLOAT x1, FLOAT y1, FLOAT fx, FLOAT fy, BOOL bPressed,
                             FLOAT fDead, DWORD dwDot )
{
    DrawQuad( x0, y0, x1, y1, 0xff0c1420 );
    DrawFrame( x0, y0, x1, y1, 1.0f, 0xff485870 );
    FLOAT cx = ( x0 + x1 ) / 2.0f, cy = ( y0 + y1 ) / 2.0f;
    if( fDead > 0.0f )
    {
        FLOAT dx = fDead * ( x1 - x0 - 10.0f ) / 2.0f, dy = fDead * ( y1 - y0 - 10.0f ) / 2.0f;
        DrawQuad( cx - dx, cy - dy, cx + dx, cy + dy, COLOR_DEADBAND );
    }
    DrawQuad( cx - 0.5f, y0 + 1.0f, cx + 0.5f, y1 - 1.0f, 0xff2c3a50 );
    DrawQuad( x0 + 1.0f, cy - 0.5f, x1 - 1.0f, cy + 0.5f, 0xff2c3a50 );
    FLOAT px = cx + fx * ( x1 - x0 - 10.0f ) / 2.0f;
    FLOAT py = cy + fy * ( y1 - y0 - 10.0f ) / 2.0f;
    DrawDisc( px, py, bPressed ? 7.0f : 5.0f, bPressed ? COLOR_PRESSED : dwDot );
}

// A horizontal bar with a marker at f (-1..1) and the deadzone shaded.
VOID CXBoxSample::DrawDeadzoneBar( FLOAT x0, FLOAT y0, FLOAT x1, FLOAT y1, FLOAT f, BOOL bActive )
{
    FLOAT cx = ( x0 + x1 ) / 2.0f, half = ( x1 - x0 ) / 2.0f - 4.0f;
    DrawQuad( x0, y0, x1, y1, 0xff0c1420 );
    DrawQuad( cx - STICK_DEADZONE * half, y0 + 1.0f, cx + STICK_DEADZONE * half, y1 - 1.0f, COLOR_DEADBAND );
    DrawFrame( x0, y0, x1, y1, 1.0f, 0xff485870 );
    DrawQuad( cx - 0.5f, y0 - 2.0f, cx + 0.5f, y1 + 2.0f, 0xff485870 );
    FLOAT m = cx + f * half;
    DrawQuad( m - 3.0f, y0 - 3.0f, m + 3.0f, y1 + 3.0f, bActive ? COLOR_ACTIVE : COLOR_DEAD );
}

// A pedal: name, a bar filling left to right with the deadzone shaded, the
// 0..255 value and the raw value.
VOID CXBoxSample::DrawPedal( FLOAT x0, FLOAT y0, const WCHAR* strName, WORD wRaw )
{
    WCHAR str[32];
    BOOL bActive = wRaw >= PEDAL_ACTIVE_RAW;
    FLOAT bx0 = x0, bx1 = x0 + 118.0f, by0 = y0 + 16.0f, by1 = y0 + 32.0f;
    Text( x0, y0, bActive ? COLOR_LABEL : COLOR_DIM, strName, 0, 0.7f );
    DrawQuad( bx0, by0, bx1, by1, 0xff0c1420 );
    FLOAT fDead = PEDAL_ACTIVE_RAW / 65535.0f;
    DrawQuad( bx0 + 1.0f, by0 + 1.0f, bx0 + 1.0f + fDead * 116.0f, by1 - 1.0f, COLOR_DEADBAND );
    DrawQuad( bx0 + 2.0f, by0 + 2.0f, bx0 + 2.0f + ( wRaw / 65535.0f ) * 114.0f, by1 - 2.0f,
              bActive ? COLOR_ACTIVE : COLOR_DEAD );
    DrawFrame( bx0, by0, bx1, by1, 1.0f, 0xff485870 );
    DrawQuad( bx0 + 1.0f + fDead * 116.0f - 0.5f, by0 - 2.0f, bx0 + 1.0f + fDead * 116.0f + 0.5f, by1 + 2.0f, 0xffa0b0c8 );
    swprintf( str, L"%d", ByteValue( wRaw ) );
    Text( bx1 + 44.0f, y0 + 12.0f, bActive ? COLOR_ACTIVE : COLOR_LABEL, str, XBFONT_RIGHT, 0.9f );
    swprintf( str, L"raw %u", wRaw );
    Text( bx1 + 44.0f, y0, COLOR_RAW, str, XBFONT_RIGHT, 0.5f );

    // Under it, the game's own scale (0-239), lined up with the bar above: it starts
    // at raw 4096 and the game starts reacting at the marker (26 on this scale).
    int iGame = PedalGameValue( wRaw );
    FLOAT gy0 = by1 + 4.0f, gy1 = by1 + 11.0f;
    FLOAT gx0 = bx0 + 1.0f + ( PEDAL_GAME_OFFSET / 65535.0f ) * 116.0f, gx1 = bx1 - 1.0f;
    DrawQuad( gx0, gy0, gx1, gy1, 0xff0c1420 );
    DrawQuad( gx0, gy0, bx0 + 1.0f + fDead * 116.0f, gy1, COLOR_DEADBAND );
    if( iGame > 0 )
        DrawQuad( gx0, gy0 + 1.0f, gx0 + ( iGame / 239.0f ) * ( gx1 - gx0 ), gy1 - 1.0f, COLOR_GAME );
    DrawFrame( gx0, gy0, gx1, gy1, 1.0f, 0xff485870 );
    DrawQuad( bx0 + 1.0f + fDead * 116.0f - 0.5f, by1, bx0 + 1.0f + fDead * 116.0f + 0.5f, gy1 + 2.0f, 0xffa0b0c8 );
    swprintf( str, L"game %d", iGame );
    Text( bx1 + 44.0f, gy0 - 3.0f, iGame ? COLOR_GAME : COLOR_RAW, str, XBFONT_RIGHT, 0.5f );
}

static FLOAT Signed( SHORT s )   { return s / 32767.0f; }
static FLOAT Centred( WORD w )   { return ( w - 32768.0f ) / 32768.0f; }

// Block sizes, in block units; drawn side by side like the controller.
static const FLOAT LEFT_W = 220.0f, CENTRE_W = 260.0f, RIGHT_W = 220.0f, BLOCK_H = 270.0f;
static const FLOAT PEDALS_H = 64.0f;




VOID CXBoxSample::DrawBlockButtons( int iBlock, const XINPUT_STEEL_BATTALION* pSB, const XINPUT_STEEL_BATTALION_LIGHTS* pLights )
{
    for( int i = 0; i < NUM_BUTTONS; i++ )
    {
        const PANELBUTTON& b = g_Buttons[i];
        if( b.iBlock != iBlock )
            continue;
        int iLight = ButtonLight( b.iBit );
        BOOL bDown = XINPUT_SB_BUTTON_DOWN( pSB, b.iBit );
        DrawButton( b, bDown, iLight ? XINPUT_SB_GET_LIGHT( pLights, iLight ) : 0, RedLight( iLight ) );
        // Main Weapon, Lock On and Sub Weapon have no light: a white frame while pressed.
        if( !iLight && bDown )
            DrawFrame( b.x0, b.y0, b.x1, b.y1, 2.5f, 0xffffffff );
    }
}

// Left block: gear lever and its lights, rotation lever with the sight change
// stick on its head, toggle switches.
VOID CXBoxSample::DrawLeftBlock( const XINPUT_STEEL_BATTALION* pSB, const XINPUT_STEEL_BATTALION_LIGHTS* pLights )
{
    WCHAR str[64];
    DrawPanel( 0, 0, LEFT_W, BLOCK_H, L"LEFT BLOCK" );

    // Gear lever: the slot, and a light for each gear, 5 at the top to R.
    static const int gearOrder[] = { 5, 4, 3, 2, 1, XINPUT_SB_GEAR_N, XINPUT_SB_GEAR_R };
    Text( 10, 6, COLOR_DIM, L"GEAR", 0, 0.7f );
    DrawQuad( 12, 24, 24, 190, 0xff0c1420 );
    DrawFrame( 12, 24, 24, 190, 1.0f, 0xff485870 );
    int iSlot = -1;
    for( int i = 0; i < 7; i++ )
    {
        FLOAT y = 24.0f + i * 24.0f;
        DrawQuad( 24, y + 9.5f, 30, y + 10.5f, 0xff485870 );
        if( pSB->cGearLever == gearOrder[i] ) iSlot = i;
        PANELBUTTON cell = { 0, -1, 32, y, 70, y + 20.0f, GearName( gearOrder[i] ) };
        int n = GearLight( gearOrder[i] );
        DrawButton( cell, pSB->cGearLever == gearOrder[i], XINPUT_SB_GET_LIGHT( pLights, n ), RedLight( n ) );
    }
    if( iSlot >= 0 )
        DrawQuad( 14, 26.0f + iSlot * 24.0f, 22, 42.0f + iSlot * 24.0f, COLOR_ACCENT );
    Text( 41, 194, pSB->cGearLever == 0 ? COLOR_PRESSED : COLOR_LABEL,
          pSB->cGearLever == 0 ? L"between" : GearName( pSB->cGearLever ), XBFONT_CENTER_X, 0.7f );
    if( m_bOgxGear )
    {
        Text( 41, 214, COLOR_ACCENT, L"OGX-Mini", XBFONT_CENTER_X, 0.6f );
        Text( 41, 228, COLOR_ACCENT, L"gear values", XBFONT_CENTER_X, 0.5f );
    }

    // Rotation lever: the game reads signed8(raw >> 8).
    int iRot = StickValue( pSB->sRotationLever );
    BOOL bRot = StickActive( iRot );
    Text( 84, 6, COLOR_DIM, L"ROTATION LEVER", 0, 0.7f );
    DrawDeadzoneBar( 84, 24, 212, 34, Signed( pSB->sRotationLever ), bRot );
    swprintf( str, L"%d", iRot );
    Text( 148, 38, bRot ? COLOR_ACTIVE : COLOR_LABEL, str, XBFONT_CENTER_X, 0.9f );
    swprintf( str, L"raw %d", pSB->sRotationLever );
    Text( 148, 54, COLOR_RAW, str, XBFONT_CENTER_X, 0.55f );

    // Sight change stick: the game reads Y upside down.
    int iSX = StickValue( pSB->sSightChangeX ), iSY = SightYValue( pSB->sSightChangeY );
    BOOL bSX = StickActive( iSX ), bSY = StickActive( iSY );
    BOOL bSight = XINPUT_SB_BUTTON_DOWN( pSB, XINPUT_SB_BUTTON_SIGHT_CHANGE );
    Text( 84, 70, COLOR_DIM, L"SIGHT CHANGE", 0, 0.7f );
    DrawStick( 118, 86, 178, 146, Signed( pSB->sSightChangeX ), Signed( pSB->sSightChangeY ), bSight,
               STICK_DEADZONE, ( bSX || bSY ) ? COLOR_ACTIVE : COLOR_DEAD );
    swprintf( str, L"X %d", iSX );
    Text( 144, 149, bSX ? COLOR_ACTIVE : COLOR_LABEL, str, XBFONT_RIGHT, 0.75f );
    swprintf( str, L"Y %d", iSY );
    Text( 152, 149, bSY ? COLOR_ACTIVE : COLOR_LABEL, str, 0, 0.75f );
    swprintf( str, L"raw %d, %d", pSB->sSightChangeX, pSB->sSightChangeY );
    Text( 148, 163, COLOR_RAW, str, XBFONT_CENTER_X, 0.55f );

    // Toggle switches: the lever is up when the switch is on.
    Text( 84, 180, COLOR_DIM, L"TOGGLE SWITCHES", 0, 0.65f );
    for( int i = 0; i < 5; i++ )
    {
        const TOGGLE& t = g_Toggles[i];
        BOOL bOn = XINPUT_SB_BUTTON_DOWN( pSB, t.iBit );
        FLOAT x = t.x - 7.0f, y = t.y - 10.0f;
        DrawQuad( x, y, x + 14, y + 20, 0xff0c1420 );
        DrawFrame( x, y, x + 14, y + 20, 1.0f, 0xff485870 );
        if( bOn ) DrawQuad( x + 3, y + 3, x + 11, y + 10, COLOR_PRESSED );
        else      DrawQuad( x + 3, y + 10, x + 11, y + 17, 0xff6c7c94 );
        Text( t.x, t.bLabelAbove ? y - 9.0f : y + 21.0f, bOn ? COLOR_LABEL : COLOR_DIM, t.strLabel, XBFONT_CENTER_X, 0.5f );
    }
}

// Centre block: communication buttons and tuner, function switches, weapon controls.
VOID CXBoxSample::DrawCentreBlock( const XINPUT_STEEL_BATTALION* pSB, const XINPUT_STEEL_BATTALION_LIGHTS* pLights )
{
    WCHAR str[16];
    DrawPanel( 0, 0, CENTRE_W, BLOCK_H, L"CENTER BLOCK" );
    Text( 10, 67, COLOR_DIM, L"COMMUNICATION", 0, 0.6f );
    Text( 132, 110, COLOR_DIM, L"FUNCTION SWITCH", 0, 0.6f );

    // Tuner dial: 0 at 9 o'clock, clockwise, 12 at 6 o'clock; 13-15 unused.
    FLOAT tcx = 68.0f, tcy = 128.0f, tr = 32.0f;
    Text( 10, 84, COLOR_DIM, L"TUNER", 0, 0.7f );
    DrawDisc( tcx, tcy, tr + 2.0f, 0xff485870 );
    DrawDisc( tcx, tcy, tr, 0xff0c1420 );
    int iTuner = pSB->bTunerDial & 0x0f;
    for( int i = 0; i <= 12; i++ )
    {
        FLOAT a = ( 180.0f + 22.5f * i ) * D3DX_PI / 180.0f;
        DrawLine( tcx + ( tr - 6.0f ) * cosf( a ), tcy + ( tr - 6.0f ) * sinf( a ),
                  tcx + ( tr - 1.0f ) * cosf( a ), tcy + ( tr - 1.0f ) * sinf( a ),
                  i == iTuner ? 3.0f : 1.5f, i == iTuner ? COLOR_ACCENT : 0xff6c7c94 );
    }
    FLOAT na = ( 180.0f + 22.5f * iTuner ) * D3DX_PI / 180.0f;
    DrawLine( tcx, tcy, tcx + ( tr - 4.0f ) * cosf( na ), tcy + ( tr - 4.0f ) * sinf( na ), 3.0f,
              iTuner <= 12 ? COLOR_ACCENT : 0xffff5050 );
    DrawDisc( tcx, tcy, 4.0f, 0xff6c7c94 );
    swprintf( str, L"%d", iTuner );
    Text( tcx, 163, COLOR_LABEL, str, XBFONT_CENTER_X, 0.8f );

    Text( 10, 184, COLOR_DIM, L"WEAPON CONTROL", 0, 0.65f );
    DrawBlockButtons( 1, pSB, pLights );
}

// Right block: aiming lever and the buttons on it, eject, the start-up column,
// multi monitor and main monitor zoom.
VOID CXBoxSample::DrawRightBlock( const XINPUT_STEEL_BATTALION* pSB, const XINPUT_STEEL_BATTALION_LIGHTS* pLights )
{
    WCHAR str[64];
    DrawPanel( 0, 0, RIGHT_W, BLOCK_H, L"RIGHT BLOCK" );

    // Aiming lever: absolute, no deadzone; the game reads raw >> 8.
    Text( 10, 6, COLOR_DIM, L"AIMING LEVER", 0, 0.7f );
    DrawStick( 10, 22, 98, 110, Centred( pSB->wAimingX ), Centred( pSB->wAimingY ), FALSE, 0.0f, COLOR_ACCENT );
    swprintf( str, L"X %d  Y %d", ByteValue( pSB->wAimingX ), ByteValue( pSB->wAimingY ) );
    Text( 54, 113, COLOR_LABEL, str, XBFONT_CENTER_X, 0.75f );
    swprintf( str, L"raw %u, %u", pSB->wAimingX, pSB->wAimingY );
    Text( 54, 127, COLOR_RAW, str, XBFONT_CENTER_X, 0.55f );
    Text( 131, 8, COLOR_DIM, L"ON LEVER", XBFONT_CENTER_X, 0.6f );

    // Striped guard round the eject button.
    for( int i = 0; i < 7; i++ )
    {
        DrawQuad( 161.0f + i * 8.0f, 8, 165.0f + i * 8.0f, 11, 0xffffd020 );
        DrawQuad( 161.0f + i * 8.0f, 59, 165.0f + i * 8.0f, 62, 0xffffd020 );
    }
    DrawFrame( 160, 7, 218, 63, 1.0f, 0xffffd020 );

    Text( 10, 143, COLOR_DIM, L"MULTI MONITOR", 0, 0.65f );
    Text( 10, 215, COLOR_DIM, L"MAIN MONITOR ZOOM", 0, 0.65f );
    DrawBlockButtons( 2, pSB, pLights );
}

// The pedals: name, bar with the deadzone shaded, 0-255 value and raw value.
// Returns the bottom of what was drawn, in layout coordinates.
FLOAT CXBoxSample::DrawController( const XINPUT_STEEL_BATTALION* pSB, const XINPUT_STEEL_BATTALION_LIGHTS* pLights )
{
    // 4:3: shrink the blocks to fit 640; 16:9: full size, spaced out.
    FLOAT fMargin = m_bWide ? 48.0f : 36.0f;
    FLOAT fAvail  = m_fW - 2.0f * fMargin;
    FLOAT fTotal  = LEFT_W + CENTRE_W + RIGHT_W;
    FLOAT fScale  = m_bWide ? 1.0f : ( fAvail - 16.0f ) / fTotal;
    FLOAT fGap    = ( fAvail - fTotal * fScale ) / 2.0f;
    FLOAT fTop    = 66.0f;

    SetBlock( fMargin, fTop, fScale );
    DrawLeftBlock( pSB, pLights );
    SetBlock( fMargin + ( LEFT_W ) * fScale + fGap, fTop, fScale );
    DrawCentreBlock( pSB, pLights );
    SetBlock( fMargin + ( LEFT_W + CENTRE_W ) * fScale + 2.0f * fGap, fTop, fScale );
    DrawRightBlock( pSB, pLights );

    // Pedals, left to right as on the pedal unit.
    FLOAT fPedalTop = fTop + BLOCK_H * fScale + 18.0f;
    FLOAT fPedalW   = fAvail / fScale;
    SetBlock( fMargin, fPedalTop, fScale );
    DrawPanel( 0, 0, fPedalW, PEDALS_H, L"PEDALS  (controller 0-255; yellow: the game's 0-239; dark band: the game's deadzone)" );
    const WORD wPedals[3] = { pSB->wLeftPedal, pSB->wMiddlePedal, pSB->wRightPedal };
    static const WCHAR* strPedals[3] = { L"SLIDE STEP", L"BRAKE", L"ACCELERATOR" };
    FLOAT fStep = ( fPedalW - 20.0f ) / 3.0f;
    for( int i = 0; i < 3; i++ )
        DrawPedal( 10.0f + i * fStep + ( fStep - 172.0f ) / 2.0f, 10, strPedals[i], wPedals[i] );

    FLOAT fBottom = fPedalTop + PEDALS_H * fScale;
    SetBlock( 0.0f, 0.0f, 1.0f );
    return fBottom;
}




HRESULT CXBoxSample::Render()
{
    RenderGradientBackground( 0xff102038, 0xff02060c );

    m_pd3dDevice->SetRenderState( D3DRS_ZENABLE,          FALSE );
    m_pd3dDevice->SetRenderState( D3DRS_CULLMODE,         D3DCULL_NONE );
    m_pd3dDevice->SetRenderState( D3DRS_ALPHABLENDENABLE, TRUE );
    m_pd3dDevice->SetRenderState( D3DRS_SRCBLEND,         D3DBLEND_SRCALPHA );
    m_pd3dDevice->SetRenderState( D3DRS_DESTBLEND,        D3DBLEND_INVSRCALPHA );
    m_pd3dDevice->SetRenderState( D3DRS_ALPHATESTENABLE,  FALSE );
    m_pd3dDevice->SetTexture( 0, NULL );
    m_pd3dDevice->SetTextureStageState( 0, D3DTSS_COLOROP, D3DTOP_SELECTARG2 );
    m_pd3dDevice->SetTextureStageState( 0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2 );
    m_pd3dDevice->SetTextureStageState( 1, D3DTSS_COLOROP, D3DTOP_DISABLE );
    m_pd3dDevice->SetTextureStageState( 1, D3DTSS_ALPHAOP, D3DTOP_DISABLE );
    m_pd3dDevice->SetVertexShader( FVF_TLVERTEX );

    m_nText = 0;
    SetBlock( 0.0f, 0.0f, 1.0f );
    WCHAR str[96];
    FLOAT fMargin = m_bWide ? 48.0f : 36.0f;
    FLOAT fRight  = m_fW - fMargin, fMid = m_fW / 2.0f;

    int iPort = ActivePort();
    m_bOgxGear = FALSE;
    const XINPUT_STEEL_BATTALION* pSB = NULL;
    XINPUT_STEEL_BATTALION_LIGHTS lights;
    ZeroMemory( &lights, sizeof(lights) );
    if( iPort >= 0 )
    {
        pSB = &m_Ports[iPort].State;
        lights = m_Ports[iPort].Sent;
        m_bOgxGear = m_Ports[iPort].bOgxGear;
        swprintf( str, L"Controller on port %d", iPort + 1 );
        Text( fRight, 30, 0xff60e070, str, XBFONT_RIGHT, 0.85f );
    }
    else if( m_bDemo )
    {
        pSB = &m_DemoState;
        if( m_iLightMode != LIGHTS_FOLLOW )
            TestLights( &lights );
        else
            LightsFromState( pSB, &lights );
        Text( fRight, 30, 0xffffd040, L"DEMO MODE (made-up data)", XBFONT_RIGHT, 0.85f );
    }
    else
        Text( fRight, 30, 0xff8090a8, L"No controller", XBFONT_RIGHT, 0.85f );

    if( pSB )
    {
        FLOAT y = DrawController( pSB, &lights ) + 8.0f;
        if( m_iLightMode == LIGHTS_BANKS )
            swprintf( str, L"Light test: banks (%ls)",
                      g_strBanks[(int)( m_fLightTime / LIGHT_BANK_TIME ) % NUM_BANKS] );
        else if( m_iLightMode == LIGHTS_SINGLE )
        {
            // Lights 4..33 belong to buttons 3..32; 35.. are the gear lights.
            int n = SingleLight( (int)( m_fLightTime / LIGHT_SINGLE_TIME ) % NUM_SINGLE );
            static const WCHAR* gears[] = { L"R", L"N", L"1", L"2", L"3", L"4", L"5" };
            if( n >= XINPUT_SB_LIGHT_GEAR_R )
                swprintf( str, L"Light test: one at a time (gear %ls)", gears[n - XINPUT_SB_LIGHT_GEAR_R] );
            else
                swprintf( str, L"Light test: one at a time (%ls)", g_strButtonNames[n - 1] );
        }
        else
            wcscpy( str, m_strEvent );
        Text( fMid, y, COLOR_LABEL, str, XBFONT_CENTER_X, 0.8f );
        if( iPort >= 0 )
            Text( fMid, y + 20.0f, COLOR_DIM, L"Hold START 2 s: next light test      Hold EJECT 2 s: exit", XBFONT_CENTER_X, 0.75f );
        else
            Text( fMid, y + 20.0f, COLOR_DIM, L"Gamepad: A ends the demo, X next light test, LT + RT + BACK exits", XBFONT_CENTER_X, 0.75f );
    }
    else
    {
        Text( fMid, 200, COLOR_LABEL, L"Connect a Steel Battalion controller", XBFONT_CENTER_X, 1.0f );
        Text( fMid, 228, COLOR_DIM, L"to any controller port", XBFONT_CENTER_X, 0.85f );
        if( m_strEvent[0] )
            Text( fMid, 270, 0xffffd040, m_strEvent, XBFONT_CENTER_X, 0.85f );

        // Diagnostics: what the USB stack reports, for bug reports.
        WCHAR strSB[16], strPad[16], strErr[48], str[128];
        PortList( strSB, m_dwSBMask );
        DWORD dwPads = 0;
        for( int i = 0; i < 4; i++ )
            if( m_Gamepad[i].hDevice ) dwPads |= 1 << i;
        PortList( strPad, dwPads );
        if( m_dwOpenError )
            swprintf( strErr, L"port %d error %lu", m_iOpenErrorPort + 1, m_dwOpenError );
        else
            wcscpy( strErr, L"none" );
        swprintf( str, L"USB stack sees  Steel Battalion: %ls    Gamepad: %ls", strSB, strPad );
        Text( fMid, 320, COLOR_RAW, str, XBFONT_CENTER_X, 0.6f );
        swprintf( str, L"Plug-ins %lu, removals %lu, open failures: %ls, %lu s since start",
                  m_dwSBInserts, m_dwSBRemoves, strErr, (DWORD)m_fAppTime );
        Text( fMid, 336, COLOR_RAW, str, XBFONT_CENTER_X, 0.6f );
        Text( fMid, 410, COLOR_DIM, L"Gamepad: A shows a demo of the screen", XBFONT_CENTER_X, 0.85f );
        Text( fMid, 430, COLOR_DIM, L"LT + RT + BACK (hold 1 s) exits to the dashboard", XBFONT_CENTER_X, 0.85f );
    }

    Text( fRight, 452, 0xff607088, SBCT_BUILD_LABEL, XBFONT_RIGHT, 0.6f );
    if( m_bOgxGear )
        Text( fRight, 436, COLOR_ACCENT, L"OGX-Mini gear values received", XBFONT_RIGHT, 0.6f );

    // Text, in two font batches.
    m_Font16.Begin();
    m_Font16.SetScaleFactors( m_fSX, m_fSY );
    m_Font16.DrawText( fMargin * m_fSX, 24.0f * m_fSY, 0xffffffff, L"Steel Battalion Controller Tester" );
    m_Font16.SetScaleFactors( 1.0f, 1.0f );
    m_Font16.End();

    m_Font12.Begin();
    for( int i = 0; i < m_nText; i++ )
    {
        const QUEUEDTEXT& t = m_Text[i];
        if( !t.str[0] )
            continue;
        m_Font12.SetScaleFactors( t.fScaleX, t.fScaleY );
        m_Font12.DrawText( t.x, t.y, t.dwColor, t.str, t.dwFlags );
    }
    m_Font12.SetScaleFactors( 1.0f, 1.0f );
    m_Font12.End();

    m_pd3dDevice->Present( NULL, NULL, NULL, NULL );
    return S_OK;
}
