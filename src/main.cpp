//-----------------------------------------------------------------------------
// File: main.cpp
//
// SBC Tester: shows everything a Steel Battalion controller reports, on one
// screen laid out like the controller's panel, and drives its button lights.
//
//   - Every button, toggle switch, lever, pedal, the tuner dial and the gear
//     lever are drawn where they sit on the real panel.
//   - Each button's light follows its button; the gear lights follow the lever.
//   - Light test: at connect, and when START is held for 2 s (or X on a
//     gamepad), every light sweeps from off to full and back.
//   - The report data is shown in hex along the bottom, so unknown bits can be
//     checked.
//   - Demo mode (press A on a gamepad while no controller is connected) feeds
//     made-up reports, so the screen can be checked without the controller,
//     e.g. in xemu.
//   - Exit to the dashboard: hold EJECT for 2 s, or LT + RT + BACK on a pad for 1 s.
//
// Needs XDEVICE_TYPE_STEEL_BATTALION from RXDK-Libs (branch sbc-xid or later).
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

// A panel button: report bit, position and short label.
struct PANELBUTTON
{
    int          iBit;
    FLOAT        x0, y0, x1, y1;
    const WCHAR* strLabel;
};

static const PANELBUTTON g_Buttons[] =
{
    // Centre block: communication buttons
    { XINPUT_SB_BUTTON_COMM1, 212, 62, 252, 84, L"COMM1" },
    { XINPUT_SB_BUTTON_COMM2, 256, 62, 296, 84, L"COMM2" },
    { XINPUT_SB_BUTTON_COMM3, 300, 62, 340, 84, L"COMM3" },
    { XINPUT_SB_BUTTON_COMM4, 344, 62, 384, 84, L"COMM4" },
    { XINPUT_SB_BUTTON_COMM5, 388, 62, 428, 84, L"COMM5" },
    // Centre block: function grid
    { XINPUT_SB_BUTTON_F1,                300,  96, 342, 122, L"F1" },
    { XINPUT_SB_BUTTON_TANK_DETACH,       345,  96, 387, 122, L"TANK DETACH" },
    { XINPUT_SB_BUTTON_FSS,               390,  96, 432, 122, L"F.S.S." },
    { XINPUT_SB_BUTTON_F2,                300, 125, 342, 151, L"F2" },
    { XINPUT_SB_BUTTON_OVERRIDE,          345, 125, 387, 151, L"OVERRIDE" },
    { XINPUT_SB_BUTTON_MANIPULATOR,       390, 125, 432, 151, L"MANIPU-LATOR" },
    { XINPUT_SB_BUTTON_F3,                300, 154, 342, 180, L"F3" },
    { XINPUT_SB_BUTTON_NIGHT_SCOPE,       345, 154, 387, 180, L"NIGHT SCOPE" },
    { XINPUT_SB_BUTTON_LINE_COLOR_CHANGE, 390, 154, 432, 180, L"LINE COLOR" },
    // Centre block: weapon controls
    { XINPUT_SB_BUTTON_WASHING,             212, 222, 284, 248, L"WASHING" },
    { XINPUT_SB_BUTTON_EXTINGUISHER,        288, 222, 360, 248, L"EXTIN-GUISHER" },
    { XINPUT_SB_BUTTON_CHAFF,               364, 222, 432, 248, L"CHAFF" },
    { XINPUT_SB_BUTTON_MAIN_WEAPON_CONTROL, 212, 252, 284, 278, L"MAIN" },
    { XINPUT_SB_BUTTON_SUB_WEAPON_CONTROL,  288, 252, 360, 278, L"SUB" },
    { XINPUT_SB_BUTTON_MAGAZINE_CHANGE,     364, 252, 432, 278, L"MAGAZINE CHANGE" },
    // Right block: multi monitor and main monitor
    { XINPUT_SB_BUTTON_OPEN_CLOSE,             452,  62, 496,  88, L"OPEN/CLOSE" },
    { XINPUT_SB_BUTTON_MODE_SELECT,            500,  62, 544,  88, L"MODE SELECT" },
    { XINPUT_SB_BUTTON_MAP_ZOOM_IN_OUT,        452,  92, 496, 118, L"MAP ZOOM" },
    { XINPUT_SB_BUTTON_SUB_MONITOR_MODE_SELECT,500,  92, 544, 118, L"SUB MONITOR" },
    { XINPUT_SB_BUTTON_EJECT,                  556,  64, 598,  92, L"EJECT" },
    { XINPUT_SB_BUTTON_MAIN_MONITOR_ZOOM_IN,   556, 130, 600, 154, L"ZOOM IN" },
    { XINPUT_SB_BUTTON_MAIN_MONITOR_ZOOM_OUT,  556, 158, 600, 182, L"ZOOM OUT" },
    { XINPUT_SB_BUTTON_COCKPIT_HATCH,          556, 200, 600, 226, L"COCKPIT HATCH" },
    { XINPUT_SB_BUTTON_IGNITION,               556, 230, 600, 256, L"IGNITION" },
    { XINPUT_SB_BUTTON_START,                  556, 260, 600, 286, L"START" },
    // Right block: aiming lever head
    { XINPUT_SB_BUTTON_MAIN_WEAPON, 452, 240, 497, 262, L"MAIN WEAPON" },
    { XINPUT_SB_BUTTON_LOCK_ON,     501, 240, 546, 262, L"LOCK ON" },
    { XINPUT_SB_BUTTON_SUB_WEAPON,  452, 266, 546, 288, L"SUB WEAPON (TRIGGER)" },
};
static const int NUM_BUTTONS = sizeof(g_Buttons) / sizeof(g_Buttons[0]);

// Toggle switches, in panel order (left to right).
struct TOGGLE { int iBit; const WCHAR* strLabel; };
static const TOGGLE g_Toggles[] =
{
    { XINPUT_SB_TOGGLE_FILT_CONTROL_SYSTEM, L"FILT" },
    { XINPUT_SB_TOGGLE_OXYGEN_SUPPLY,       L"OXYGEN" },
    { XINPUT_SB_TOGGLE_BUFFER_MATERIAL,     L"BUFFER" },
    { XINPUT_SB_TOGGLE_FUEL_FLOW_RATE,      L"FUEL" },
    { XINPUT_SB_TOGGLE_VT_LOCATION,         L"VT-LOC" },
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
// One controller port
//-----------------------------------------------------------------------------
static const int LIGHT_TEST_STEPS = 32;     // 0..15..0, one step per 1/30 s

struct SBCPORT
{
    HANDLE                        hDevice;
    DWORD                         dwPacket;
    XINPUT_STEEL_BATTALION        State;
    XINPUT_FEEDBACK               Feedback;   // must stay put while a send is pending
    BOOL                          bPending;
    XINPUT_STEEL_BATTALION_LIGHTS Sent;       // what the lights show now
    int                           iLightTest; // >= 0 while the light test runs
    FLOAT                         fLightTestTimer;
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
    FLOAT x, y, fScale;
    DWORD dwColor, dwFlags;
    BOOL  bBig;
    WCHAR str[64];
};
static const int MAX_TEXT = 160;

static const DWORD COLOR_PANEL     = 0xc0182030;
static const DWORD COLOR_BUTTON    = 0xff2c3646;
static const DWORD COLOR_PRESSED   = 0xffffa020;
static const DWORD COLOR_LABEL     = 0xffd8e0ec;
static const DWORD COLOR_DIM       = 0xff8090a8;
static const DWORD COLOR_HEADING   = 0xff70a0e0;
static const DWORD COLOR_ACCENT    = 0xff40d0ff;

static DWORD LightColor( int iLevel )   // a light's glow, 0..15
{
    DWORD v = 0x40 + iLevel * 12;
    return 0xff000000 | ( v << 16 ) | ( v << 8 ) | 0x20;
}




//-----------------------------------------------------------------------------
// Application
//-----------------------------------------------------------------------------
class CXBoxSample : public CXBApplication
{
    CXBFont    m_Font16;
    CXBFont    m_Font12;

    SBCPORT    m_Ports[4];
    BOOL       m_bDemo;
    XINPUT_STEEL_BATTALION m_DemoState;
    FLOAT      m_fStartHeld, m_fEjectHeld, m_fPadExitHeld;
    WCHAR      m_strEvent[96];
    XINPUT_STEEL_BATTALION m_LastShown;

    QUEUEDTEXT m_Text[MAX_TEXT];
    int        m_nText;

    XDEVICE_PREALLOC_TYPE m_DeviceTypes[2];

    VOID   OpenPort( int iPort );
    VOID   ClosePort( int iPort );
    VOID   UpdatePort( int iPort );
    VOID   SendLights( int iPort, const XINPUT_STEEL_BATTALION_LIGHTS* pWant );
    VOID   UpdateDemo();
    VOID   ExitToDashboard();
    int    ActivePort();

    VOID   Text( FLOAT x, FLOAT y, DWORD dwColor, const WCHAR* str, DWORD dwFlags = 0, FLOAT fScale = 1.0f );
    VOID   FitText( FLOAT x0, FLOAT y0, FLOAT x1, FLOAT y1, DWORD dwColor, const WCHAR* str );
    VOID   DrawQuad( FLOAT x0, FLOAT y0, FLOAT x1, FLOAT y1, DWORD dwColor );
    VOID   DrawFrame( FLOAT x0, FLOAT y0, FLOAT x1, FLOAT y1, FLOAT t, DWORD dwColor );
    VOID   DrawLine( FLOAT x0, FLOAT y0, FLOAT x1, FLOAT y1, FLOAT w, DWORD dwColor );
    VOID   DrawDisc( FLOAT cx, FLOAT cy, FLOAT r, DWORD dwColor );
    VOID   DrawPanel( FLOAT x0, FLOAT y0, FLOAT x1, FLOAT y1, const WCHAR* strTitle );
    VOID   DrawButton( const PANELBUTTON& b, BOOL bDown, int iLight );
    VOID   DrawStick( FLOAT x0, FLOAT y0, FLOAT x1, FLOAT y1, FLOAT fx, FLOAT fy, BOOL bPressed );
    VOID   DrawController( const XINPUT_STEEL_BATTALION* pSB, const XINPUT_STEEL_BATTALION_LIGHTS* pLights );

public:
    HRESULT Initialize();
    HRESULT FrameMove();
    HRESULT Render();

    CXBoxSample();
};




VOID __cdecl main()
{
    CXBoxSample xbApp;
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
    for( int i = 0; i < 4; i++ )
        m_Ports[i].iLightTest = -1;
    m_bDemo        = FALSE;
    ZeroMemory( &m_DemoState, sizeof(m_DemoState) );
    ZeroMemory( &m_LastShown, sizeof(m_LastShown) );
    m_fStartHeld   = 0.0f;
    m_fEjectHeld   = 0.0f;
    m_fPadExitHeld = 0.0f;
    m_strEvent[0]  = L'\0';
    m_nText        = 0;

    // One Steel Battalion handle per port (the default is one in all).
    m_DeviceTypes[0].DeviceType = XDEVICE_TYPE_GAMEPAD;
    m_DeviceTypes[0].dwPreallocCount = 4;
    m_DeviceTypes[1].DeviceType = XDEVICE_TYPE_STEEL_BATTALION;
    m_DeviceTypes[1].dwPreallocCount = 4;
    m_InputDeviceTypes      = m_DeviceTypes;
    m_dwNumInputDeviceTypes = 2;
}




HRESULT CXBoxSample::Initialize()
{
    if( FAILED( m_Font16.Create( "Font16.xpr" ) ) )
        return XBAPPERR_MEDIANOTFOUND;
    if( FAILED( m_Font12.Create( "Font12.xpr" ) ) )
        return XBAPPERR_MEDIANOTFOUND;

    DWORD dwDevices = XGetDevices( XDEVICE_TYPE_STEEL_BATTALION );
    for( int i = 0; i < 4; i++ )
        if( dwDevices & ( 1 << i ) )
            OpenPort( i );

    printf( "SBCT READY\n" );
    printf( "SBCT SCREEN main\n" );
    return S_OK;
}




//-----------------------------------------------------------------------------
// Devices
//-----------------------------------------------------------------------------
VOID CXBoxSample::OpenPort( int iPort )
{
    SBCPORT* p = &m_Ports[iPort];
    if( p->hDevice )
        return;
    ZeroMemory( p, sizeof(*p) );
    p->iLightTest = -1;
    p->hDevice = XInputOpen( XDEVICE_TYPE_STEEL_BATTALION, iPort, XDEVICE_NO_SLOT, NULL );
    if( !p->hDevice )
    {
        printf( "SBCT device open failed %d (error %lu)\n", iPort + 1, GetLastError() );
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
    p->iLightTest = 0;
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

    // Light test: at connect, or START held for 2 s.
    if( p->iLightTest >= 0 )
    {
        p->fLightTestTimer += m_fElapsedTime;
        while( p->fLightTestTimer >= 1.0f / 30.0f && p->iLightTest >= 0 )
        {
            p->fLightTestTimer -= 1.0f / 30.0f;
            if( ++p->iLightTest >= LIGHT_TEST_STEPS )
                p->iLightTest = -1;
        }
    }

    XINPUT_STEEL_BATTALION_LIGHTS want;
    if( p->iLightTest >= 0 )
    {
        int iLevel = p->iLightTest < 16 ? p->iLightTest : 31 - p->iLightTest;
        ZeroMemory( &want, sizeof(want) );
        for( int n = XINPUT_SB_LIGHT_FIRST; n <= XINPUT_SB_LIGHT_LAST; n++ )
            XINPUT_SB_SET_LIGHT( &want, n, iLevel );
    }
    else
        LightsFromState( &p->State, &want );
    SendLights( iPort, &want );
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
        for( int i = 0; i < 4; i++ )
        {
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

    // Light test: START held 2 s, or X on a gamepad.
    if( iPort >= 0 )
    {
        const XINPUT_STEEL_BATTALION* pSB = &m_Ports[iPort].State;
        m_fStartHeld = XINPUT_SB_BUTTON_DOWN( pSB, XINPUT_SB_BUTTON_START ) ? m_fStartHeld + m_fElapsedTime : 0.0f;
        BOOL bTest = pPad->bPressedAnalogButtons[XINPUT_GAMEPAD_X];
        if( m_fStartHeld >= 2.0f )
        {
            bTest = TRUE;
            m_fStartHeld = -1000.0f;    // once per hold
        }
        if( bTest )
        {
            printf( "SBCT light test\n" );
            for( int i = 0; i < 4; i++ )
                if( m_Ports[i].hDevice )
                {
                    m_Ports[i].iLightTest = 0;
                    m_Ports[i].fLightTestTimer = 0.0f;
                }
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
    t->x = x; t->y = y; t->dwColor = dwColor; t->dwFlags = dwFlags; t->fScale = fScale;
    t->bBig = FALSE;
    wcsncpy( t->str, str, 63 );
    t->str[63] = L'\0';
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
    TLVERTEX v[4] =
    {
        { x0, y0, 0.0f, 1.0f, dwColor },
        { x1, y0, 0.0f, 1.0f, dwColor },
        { x0, y1, 0.0f, 1.0f, dwColor },
        { x1, y1, 0.0f, 1.0f, dwColor },
    };
    m_pd3dDevice->DrawPrimitiveUP( D3DPT_TRIANGLESTRIP, 2, v, sizeof(TLVERTEX) );
}

VOID CXBoxSample::DrawFrame( FLOAT x0, FLOAT y0, FLOAT x1, FLOAT y1, FLOAT t, DWORD dwColor )
{
    DrawQuad( x0, y0, x1, y0 + t, dwColor );
    DrawQuad( x0, y1 - t, x1, y1, dwColor );
    DrawQuad( x0, y0 + t, x0 + t, y1 - t, dwColor );
    DrawQuad( x1 - t, y0 + t, x1, y1 - t, dwColor );
}

VOID CXBoxSample::DrawLine( FLOAT x0, FLOAT y0, FLOAT x1, FLOAT y1, FLOAT w, DWORD dwColor )
{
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
    TLVERTEX v[26];
    v[0].x = cx; v[0].y = cy; v[0].z = 0.0f; v[0].rhw = 1.0f; v[0].color = dwColor;
    for( int i = 0; i <= 24; i++ )
    {
        FLOAT a = i * ( 2.0f * D3DX_PI / 24.0f );
        v[i + 1].x = cx + r * cosf( a );
        v[i + 1].y = cy + r * sinf( a );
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

VOID CXBoxSample::DrawButton( const PANELBUTTON& b, BOOL bDown, int iLight )
{
    // The frame glows with the button's light (-1: no light on this button).
    DWORD dwFrame = iLight > 0 ? LightColor( iLight ) : 0xff485870;
    DrawQuad( b.x0, b.y0, b.x1, b.y1, bDown ? COLOR_PRESSED : COLOR_BUTTON );
    DrawFrame( b.x0, b.y0, b.x1, b.y1, iLight > 0 ? 2.0f : 1.0f, dwFrame );
    FitText( b.x0, b.y0, b.x1, b.y1, bDown ? 0xff101010 : COLOR_LABEL, b.strLabel );
}

// A square with crosshairs and a dot at (fx, fy), each -1..1.
VOID CXBoxSample::DrawStick( FLOAT x0, FLOAT y0, FLOAT x1, FLOAT y1, FLOAT fx, FLOAT fy, BOOL bPressed )
{
    DrawQuad( x0, y0, x1, y1, 0xff0c1420 );
    DrawFrame( x0, y0, x1, y1, 1.0f, 0xff485870 );
    FLOAT cx = ( x0 + x1 ) / 2.0f, cy = ( y0 + y1 ) / 2.0f;
    DrawQuad( cx - 0.5f, y0 + 1.0f, cx + 0.5f, y1 - 1.0f, 0xff2c3a50 );
    DrawQuad( x0 + 1.0f, cy - 0.5f, x1 - 1.0f, cy + 0.5f, 0xff2c3a50 );
    FLOAT px = cx + fx * ( x1 - x0 - 10.0f ) / 2.0f;
    FLOAT py = cy + fy * ( y1 - y0 - 10.0f ) / 2.0f;
    DrawDisc( px, py, bPressed ? 7.0f : 5.0f, bPressed ? COLOR_PRESSED : COLOR_ACCENT );
}

static FLOAT Signed( SHORT s )   { return s / 32767.0f; }
static FLOAT Centred( WORD w )   { return ( w - 32768.0f ) / 32768.0f; }




VOID CXBoxSample::DrawController( const XINPUT_STEEL_BATTALION* pSB, const XINPUT_STEEL_BATTALION_LIGHTS* pLights )
{
    WCHAR str[64];

    //---- Left block: rotation lever, sight change stick, gears, toggles ----
    DrawPanel( 36, 56, 196, 318, NULL );
    Text( 44, 60, COLOR_DIM, L"ROTATION LEVER", 0, 0.7f );
    DrawQuad( 44, 74, 188, 84, 0xff0c1420 );
    DrawFrame( 44, 74, 188, 84, 1.0f, 0xff485870 );
    DrawQuad( 115.5f, 72, 116.5f, 86, 0xff485870 );
    FLOAT fRot = 116.0f + Signed( pSB->sRotationLever ) * 70.0f;
    DrawQuad( fRot - 3.0f, 71, fRot + 3.0f, 87, COLOR_ACCENT );
    swprintf( str, L"%d", pSB->sRotationLever );
    Text( 188, 60, COLOR_LABEL, str, XBFONT_RIGHT, 0.7f );

    BOOL bSight = XINPUT_SB_BUTTON_DOWN( pSB, XINPUT_SB_BUTTON_SIGHT_CHANGE );
    DrawStick( 44, 104, 120, 180, Signed( pSB->sSightChangeX ), Signed( pSB->sSightChangeY ), bSight );
    Text( 44, 92, COLOR_DIM, L"SIGHT CHANGE", 0, 0.7f );
    swprintf( str, L"%d, %d", pSB->sSightChangeX, pSB->sSightChangeY );
    Text( 82, 182, COLOR_LABEL, str, XBFONT_CENTER_X, 0.7f );

    // Gear slot, 5 at the top to R at the bottom.
    static const int gearOrder[] = { 5, 4, 3, 2, 1, XINPUT_SB_GEAR_N, XINPUT_SB_GEAR_R };
    Text( 164, 92, COLOR_DIM, L"GEAR", XBFONT_CENTER_X, 0.7f );
    for( int i = 0; i < 7; i++ )
    {
        PANELBUTTON cell = { -1, 140, 106.0f + i * 16.0f, 188, 120.0f + i * 16.0f, GearName( gearOrder[i] ) };
        int iLevel = XINPUT_SB_GET_LIGHT( pLights, GearLight( gearOrder[i] ) );
        DrawButton( cell, pSB->cGearLever == gearOrder[i], iLevel );
    }
    Text( 164, 218, pSB->cGearLever == 0 ? COLOR_PRESSED : COLOR_LABEL,
          pSB->cGearLever == 0 ? L"between" : GearName( pSB->cGearLever ), XBFONT_CENTER_X, 0.7f );

    // Toggle switches, in panel order: the lever is up when the switch is on.
    Text( 44, 238, COLOR_DIM, L"TOGGLE SWITCHES", 0, 0.7f );
    for( int i = 0; i < 5; i++ )
    {
        FLOAT x = 48.0f + i * 30.0f, y = 252.0f;
        BOOL bOn = XINPUT_SB_BUTTON_DOWN( pSB, g_Toggles[i].iBit );
        DrawQuad( x, y, x + 16, y + 30, 0xff0c1420 );
        DrawFrame( x, y, x + 16, y + 30, 1.0f, 0xff485870 );
        if( bOn ) DrawQuad( x + 3, y + 3, x + 13, y + 15, COLOR_PRESSED );
        else      DrawQuad( x + 3, y + 15, x + 13, y + 27, 0xff6c7c94 );
        Text( x + 8.0f, y + ( ( i & 1 ) ? 44.0f : 33.0f ), bOn ? COLOR_LABEL : COLOR_DIM, g_Toggles[i].strLabel, XBFONT_CENTER_X, 0.55f );
    }

    //---- Centre block: comm, tuner, function grid, weapon controls ----
    DrawPanel( 204, 56, 436, 318, NULL );

    // Tuner dial: 0 at 9 o'clock, clockwise, 12 at 6 o'clock; 13-15 unused.
    FLOAT tcx = 250.0f, tcy = 146.0f, tr = 30.0f;
    Text( 212, 92, COLOR_DIM, L"TUNER", 0, 0.7f );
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
    Text( tcx, 180, COLOR_LABEL, str, XBFONT_CENTER_X, 0.8f );
    Text( 322, 208, COLOR_DIM, L"WEAPON CONTROLS", XBFONT_CENTER_X, 0.7f );

    //---- Right block: aiming lever ----
    DrawPanel( 444, 56, 604, 318, NULL );
    Text( 499, 124, COLOR_DIM, L"AIMING LEVER", XBFONT_CENTER_X, 0.7f );
    DrawStick( 460, 138, 538, 216, Centred( pSB->wAimingX ), Centred( pSB->wAimingY ), FALSE );
    swprintf( str, L"%u, %u", pSB->wAimingX, pSB->wAimingY );
    Text( 499, 218, COLOR_LABEL, str, XBFONT_CENTER_X, 0.7f );
    // Striped guard round the eject button.
    for( int i = 0; i < 6; i++ )
        DrawQuad( 552.0f + i * 8.0f, 60, 556.0f + i * 8.0f, 63, 0xffffd020 );
    DrawFrame( 552, 60, 602, 96, 1.0f, 0xffffd020 );

    //---- Buttons ----
    for( int i = 0; i < NUM_BUTTONS; i++ )
    {
        const PANELBUTTON& b = g_Buttons[i];
        int iLight = ButtonLight( b.iBit );
        DrawButton( b, XINPUT_SB_BUTTON_DOWN( pSB, b.iBit ), iLight ? XINPUT_SB_GET_LIGHT( pLights, iLight ) : 0 );
    }

    //---- Pedals ----
    DrawPanel( 36, 338, 236, 404, L"PEDALS" );
    const WORD wPedals[3] = { pSB->wLeftPedal, pSB->wMiddlePedal, pSB->wRightPedal };
    static const WCHAR* strPedals[3] = { L"LEFT", L"MIDDLE", L"RIGHT" };
    for( int i = 0; i < 3; i++ )
    {
        FLOAT x0 = 46.0f + i * 64.0f, x1 = x0 + 52.0f;
        DrawQuad( x0, 344, x1, 372, 0xff0c1420 );
        DrawFrame( x0, 344, x1, 372, 1.0f, 0xff485870 );
        FLOAT fFill = wPedals[i] / 65535.0f;
        DrawQuad( x0 + 2.0f, 370.0f - 24.0f * fFill, x1 - 2.0f, 370, COLOR_ACCENT );
        Text( ( x0 + x1 ) / 2.0f, 374, COLOR_DIM, strPedals[i], XBFONT_CENTER_X, 0.65f );
        swprintf( str, L"%u", wPedals[i] );
        Text( ( x0 + x1 ) / 2.0f, 387, COLOR_LABEL, str, XBFONT_CENTER_X, 0.65f );
    }

    //---- Report data in hex ----
    DrawPanel( 244, 338, 604, 404, L"REPORT DATA (BYTES 2-25)" );
    const BYTE* pb = (const BYTE*)pSB;
    for( int row = 0; row < 2; row++ )
    {
        WCHAR* p = str;
        for( int i = 0; i < 12; i++ )
            p += swprintf( p, L"%02X ", pb[row * 12 + i] );
        Text( 254, 346.0f + row * 18.0f, COLOR_LABEL, str, 0, 0.85f );
    }
    swprintf( str, L"buttons %04X %04X %04X", pSB->wButtons[2], pSB->wButtons[1], pSB->wButtons[0] );
    Text( 596, 386, COLOR_DIM, str, XBFONT_RIGHT, 0.65f );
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
    WCHAR str[96];

    int iPort = ActivePort();
    const XINPUT_STEEL_BATTALION* pSB = NULL;
    XINPUT_STEEL_BATTALION_LIGHTS lights;
    ZeroMemory( &lights, sizeof(lights) );
    if( iPort >= 0 )
    {
        pSB = &m_Ports[iPort].State;
        lights = m_Ports[iPort].Sent;
        swprintf( str, L"Controller on port %d", iPort + 1 );
        Text( 604, 30, 0xff60e070, str, XBFONT_RIGHT, 0.85f );
    }
    else if( m_bDemo )
    {
        pSB = &m_DemoState;
        LightsFromState( pSB, &lights );
        Text( 604, 30, 0xffffd040, L"DEMO MODE (made-up data)", XBFONT_RIGHT, 0.85f );
    }
    else
        Text( 604, 30, 0xff8090a8, L"No controller", XBFONT_RIGHT, 0.85f );

    if( pSB )
    {
        DrawController( pSB, &lights );
        Text( 320, 410, COLOR_LABEL, m_strEvent, XBFONT_CENTER_X, 0.85f );
        if( iPort >= 0 )
            Text( 320, 430, COLOR_DIM, L"Hold START 2 s: light test      Hold EJECT 2 s: exit", XBFONT_CENTER_X, 0.8f );
        else
            Text( 320, 430, COLOR_DIM, L"Gamepad: A ends the demo, LT + RT + BACK exits", XBFONT_CENTER_X, 0.8f );
    }
    else
    {
        Text( 320, 200, COLOR_LABEL, L"Connect a Steel Battalion controller", XBFONT_CENTER_X, 1.0f );
        Text( 320, 228, COLOR_DIM, L"to any controller port", XBFONT_CENTER_X, 0.85f );
        if( m_strEvent[0] )
            Text( 320, 270, 0xffffd040, m_strEvent, XBFONT_CENTER_X, 0.85f );
        Text( 320, 410, COLOR_DIM, L"Gamepad: A shows a demo of the screen", XBFONT_CENTER_X, 0.85f );
        Text( 320, 430, COLOR_DIM, L"LT + RT + BACK (hold 1 s) exits to the dashboard", XBFONT_CENTER_X, 0.85f );
    }

    // Text, in two font batches.
    m_Font16.Begin();
    m_Font16.SetScaleFactors( 1.0f, 1.0f );
    m_Font16.DrawText( 36, 24, 0xffffffff, L"Steel Battalion Controller Tester" );
    m_Font16.End();

    m_Font12.Begin();
    for( int i = 0; i < m_nText; i++ )
    {
        const QUEUEDTEXT& t = m_Text[i];
        if( !t.str[0] )
            continue;
        m_Font12.SetScaleFactors( t.fScale, t.fScale );
        m_Font12.DrawText( t.x, t.y, t.dwColor, t.str, t.dwFlags );
    }
    m_Font12.SetScaleFactors( 1.0f, 1.0f );
    m_Font12.End();

    m_pd3dDevice->Present( NULL, NULL, NULL, NULL );
    return S_OK;
}
