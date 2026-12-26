// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <map>
#include <string>
#include <thread>
#include <vector>

#include <poll.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <unistd.h>
#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/extensions/XInput2.h>
#include <X11/extensions/XShm.h>
#include <X11/extensions/Xrandr.h>

#include <Bar/Linux/SEScreenStrip.h>

namespace
{

const int SETOUCHBAR_STRIP_HEIGHT = 60; // in the bar's pixels, for which SEBarScreen draws keys
const int SETOUCHBAR_MOUSE = 0;         // the finger of the mouse; touches count from 1
const char SETOUCHBAR_BORDER_NAME[] = "SE TouchBar border";
const int SETOUCHBAR_SETTLE_STEP = 50;  // ms between looks at the room the desktop leaves free
const int SETOUCHBAR_SETTLE_STEPS = 40; // at most

std::atomic<int> s_iErrors{ 0 };

int CountError( Display*, XErrorEvent* )
{
	++s_iErrors; // for instance a window that closed while we looked at it
	return 0;
}

void OnLost( Display*, void* _pLost )
{
	// Returning, rather than exiting as Xlib would, lets us throw.
	static_cast<std::atomic<bool>*>( _pLost )->store( true );
}

// From Xft.dpi, which GNOME sets to 96 times its scale.
int ScaleOf( Display* _pDisplay )
{
	const char* resources = XResourceManagerString( _pDisplay );
	const char* found = resources ? std::strstr( resources, "Xft.dpi:" ) : nullptr;
	if ( !found )
	{
		return 1;
	}
	const double dpi = std::atof( found + std::strlen( "Xft.dpi:" ) );
	return std::clamp( static_cast<int>( std::lround( dpi / 96.0 ) ), 1, 4 );
}

int ShiftOf( unsigned long _ulMask )
{
	int shift = 0;
	while ( _ulMask && !( _ulMask & 1 ) )
	{
		_ulMask >>= 1;
		++shift;
	}
	return shift;
}

struct SEMonitor
{
	int m_iX = 0, m_iY = 0, m_iWidth = 0, m_iHeight = 0;

	bool operator==( const SEMonitor& _Other ) const
	{
		return m_iX == _Other.m_iX && m_iY == _Other.m_iY && m_iWidth == _Other.m_iWidth && m_iHeight == _Other.m_iHeight;
	}
};

// The main screen, or the first one if none is marked main.
SEMonitor MainMonitor( Display* _pDisplay )
{
	SEMonitor monitor{ 0, 0, DisplayWidth( _pDisplay, DefaultScreen( _pDisplay ) ), DisplayHeight( _pDisplay, DefaultScreen( _pDisplay ) ) };
	int count = 0;
	XRRMonitorInfo* monitors = XRRGetMonitors( _pDisplay, DefaultRootWindow( _pDisplay ), True, &count );
	for ( int i = 0; i < count; ++i )
	{
		if ( monitors[i].primary || i == 0 )
		{
			monitor = { monitors[i].x, monitors[i].y, monitors[i].width, monitors[i].height };
		}
	}
	if ( monitors )
	{
		XRRFreeMonitors( monitors );
	}
	return monitor;
}

// A property of the root window or another one, as numbers. Empty if it is not there.
std::vector<long> ReadNumbers( Display* _pDisplay, Window _Window, const char* _szName, Atom _Type )
{
	Atom type = 0;
	int format = 0;
	unsigned long count = 0, after = 0;
	unsigned char* data = nullptr;
	std::vector<long> numbers;
	if ( XGetWindowProperty( _pDisplay, _Window, XInternAtom( _pDisplay, _szName, False ), 0, 4096, False, _Type, &type, &format, &count, &after, &data ) ==
	         Success &&
	     data && format == 32 )
	{
		const long* values = reinterpret_cast<const long*>( data ); // Xlib hands 32-bit values over as longs
		numbers.assign( values, values + count );
	}
	if ( data )
	{
		XFree( data );
	}
	return numbers;
}

/// The pixels of one window, in memory shared with the X server where it can.
struct SEPicture
{
	void Make( Display* _pDisplay, unsigned _uiWidth, unsigned _uiHeight );
	void Put( Display* _pDisplay, Window _Window, GC _Gc ) const;
	void Free( Display* _pDisplay, bool _bLost );

	/// Fills it with a picture _iScale times smaller, each pixel of which _fnPixel gives.
	template <class F> void Paint( int _iScale, F _fnPixel );

	XImage* m_pImage = nullptr;
	XShmSegmentInfo m_Shm{};
	bool m_bShm = false;
};

void SEPicture::Make( Display* _pDisplay, unsigned _uiWidth, unsigned _uiHeight )
{
	const int screen = DefaultScreen( _pDisplay );
	Visual* visual = DefaultVisual( _pDisplay, screen );
	const unsigned depth = static_cast<unsigned>( DefaultDepth( _pDisplay, screen ) );
	if ( XShmQueryExtension( _pDisplay ) )
	{
		m_pImage = XShmCreateImage( _pDisplay, visual, depth, ZPixmap, nullptr, &m_Shm, _uiWidth, _uiHeight );
		if ( m_pImage && m_pImage->bits_per_pixel == 32 )
		{
			m_Shm.shmid = shmget( IPC_PRIVATE, static_cast<std::size_t>( m_pImage->bytes_per_line ) * _uiHeight, IPC_CREAT | 0600 );
			m_Shm.shmaddr = m_Shm.shmid >= 0 ? static_cast<char*>( shmat( m_Shm.shmid, nullptr, 0 ) ) : reinterpret_cast<char*>( -1 );
			if ( m_Shm.shmaddr != reinterpret_cast<char*>( -1 ) )
			{
				m_pImage->data = m_Shm.shmaddr;
				m_Shm.readOnly = False;
				const int errors = s_iErrors;
				XShmAttach( _pDisplay, &m_Shm );
				XSync( _pDisplay, False );
				m_bShm = s_iErrors == errors; // fails over a network, for one
			}
			if ( m_Shm.shmid >= 0 )
			{
				shmctl( m_Shm.shmid, IPC_RMID, nullptr ); // freed once both sides let go, even after a crash
			}
			if ( !m_bShm && m_Shm.shmaddr != reinterpret_cast<char*>( -1 ) )
			{
				shmdt( m_Shm.shmaddr );
			}
		}
		if ( !m_bShm && m_pImage )
		{
			m_pImage->data = nullptr;
			XDestroyImage( m_pImage );
			m_pImage = nullptr;
		}
	}
	if ( !m_bShm )
	{
		const int pad = 32;
		char* data = static_cast<char*>( std::calloc( static_cast<std::size_t>( _uiWidth ) * _uiHeight, 4 ) );
		m_pImage = XCreateImage( _pDisplay, visual, depth, ZPixmap, 0, data, _uiWidth, _uiHeight, pad, 0 );
		if ( !m_pImage || m_pImage->bits_per_pixel != 32 )
		{
			throw SETouchBarError( "the screen does not take 32-bit pixels" );
		}
	}
	std::memset( m_pImage->data, 0, static_cast<std::size_t>( m_pImage->bytes_per_line ) * _uiHeight );
}

void SEPicture::Put( Display* _pDisplay, Window _Window, GC _Gc ) const
{
	const unsigned width = static_cast<unsigned>( m_pImage->width ), height = static_cast<unsigned>( m_pImage->height );
	if ( m_bShm )
	{
		XShmPutImage( _pDisplay, _Window, _Gc, m_pImage, 0, 0, 0, 0, width, height, False );
	}
	else
	{
		XPutImage( _pDisplay, _Window, _Gc, m_pImage, 0, 0, 0, 0, width, height );
	}
}

void SEPicture::Free( Display* _pDisplay, bool _bLost )
{
	if ( !m_pImage )
	{
		return;
	}
	if ( _bLost )
	{
		// Xlib cannot close a lost connection safely; only the memory is ours to free.
		if ( m_bShm )
		{
			shmdt( m_Shm.shmaddr );
		}
		m_pImage = nullptr;
		return;
	}
	if ( m_bShm )
	{
		XShmDetach( _pDisplay, &m_Shm );
		XSync( _pDisplay, False );
	}
	XDestroyImage( m_pImage ); // frees the pixels too, unless they are shared
	if ( m_bShm )
	{
		shmdt( m_Shm.shmaddr );
	}
	m_pImage = nullptr;
}

template <class F> void SEPicture::Paint( int _iScale, F _fnPixel )
{
	const int width = m_pImage->width, height = m_pImage->height;
	const std::size_t line = static_cast<std::size_t>( m_pImage->bytes_per_line );
	for ( int y = 0; y * _iScale < height; ++y )
	{
		// One line, each pixel repeated across, then the line repeated down: sharp, not smoothed.
		char* first = m_pImage->data + static_cast<std::size_t>( y * _iScale ) * line;
		auto* out = reinterpret_cast<std::uint32_t*>( first );
		for ( int x = 0; x * _iScale < width; ++x )
		{
			const std::uint32_t value = _fnPixel( x, y );
			for ( int i = 0; i < _iScale && x * _iScale + i < width; ++i ) // a cut pixel at the end rather than a gap
			{
				*out++ = value;
			}
		}
		for ( int i = 1; i < _iScale && y * _iScale + i < height; ++i )
		{
			std::memcpy( first + static_cast<std::size_t>( i ) * line, first, line );
		}
	}
}

} // namespace

struct SEScreenStrip::SEImpl
{
	/// One of the border's windows, in screen pixels and in the bar's.
	struct SESide
	{
		Window m_Window = 0;
		SEPicture m_Picture;
		int m_iX = 0, m_iY = 0, m_iWidth = 0, m_iHeight = 0;
		int m_iBarWidth = 0, m_iBarHeight = 0;
		std::vector<std::size_t> m_Sources; // of each pixel in the border's picture
	};

	~SEImpl();

	void Open( bool _bBorder );
	/// A window kept above others that never takes the focus. _Strut: as in _NET_WM_STRUT_PARTIAL.
	Window MakeDock( int _iX, int _iY, int _iWidth, int _iHeight, const char* _szName, std::vector<long> _Strut ) const;
	void Put();

	/// The room the desktop leaves free on the main screen, once the windows of an earlier border are gone.
	SEMonitor FreeRoom() const;
	void OpenBorder();
	void PutBorder();

	/// Reads what the X server has sent, without waiting.
	void HandleEvents();
	void HandleInput( XIDeviceEvent* _pEvent, int _iType );
	void Add( SETouch::eSEKind _Kind, int _iFinger, double _dX );
	void ThrowIfLost() const;

	std::uint32_t Value( const SEColor& _Color ) const
	{
		return static_cast<std::uint32_t>( _Color.m_R ) << m_iRedShift | static_cast<std::uint32_t>( _Color.m_G ) << m_iGreenShift |
		       static_cast<std::uint32_t>( _Color.m_B ) << m_iBlueShift;
	}

	Display* m_pDisplay = nullptr;
	Window m_Window = 0;
	GC m_Gc = nullptr;
	SEPicture m_Picture;
	std::atomic<bool> m_bLost{ false };
	int m_iScale = 1, m_iWidth = 0; // m_iWidth in the bar's pixels
	SEMonitor m_Monitor;
	int m_iInputOpcode = 0, m_iRandrEvent = 0;
	int m_iRedShift = 16, m_iGreenShift = 8, m_iBlueShift = 0;
	std::deque<SETouch> m_Touches;
	std::map<unsigned, int> m_Fingers; // from X's touch ids
	int m_iNextFinger = SETOUCHBAR_MOUSE + 1;
	bool m_bMouseDown = false;
	std::vector<SESide> m_Sides; // left, top, right; none without a border
	SERing m_Ring;
};

SEScreenStrip::SEImpl::~SEImpl()
{
	if ( !m_pDisplay )
	{
		return;
	}
	m_Picture.Free( m_pDisplay, m_bLost );
	for ( SESide& side : m_Sides )
	{
		side.m_Picture.Free( m_pDisplay, m_bLost );
	}
	if ( m_bLost )
	{
		return;
	}
	if ( m_Gc )
	{
		XFreeGC( m_pDisplay, m_Gc );
	}
	for ( const SESide& side : m_Sides )
	{
		XDestroyWindow( m_pDisplay, side.m_Window );
	}
	if ( m_Window )
	{
		XDestroyWindow( m_pDisplay, m_Window ); // gives the room back to other windows
	}
	XCloseDisplay( m_pDisplay );
}

void SEScreenStrip::SEImpl::ThrowIfLost() const
{
	if ( m_bLost )
	{
		throw SETouchBarError( "the X display went away" );
	}
}

void SEScreenStrip::SEImpl::Open( bool _bBorder )
{
	m_pDisplay = XOpenDisplay( nullptr );
	if ( !m_pDisplay )
	{
		throw SETouchBarError( "there is no X display" );
	}
	XSetErrorHandler( CountError );
	XSetIOErrorExitHandler( m_pDisplay, OnLost, &m_bLost );

	int event = 0, error = 0, major = 2, minor = 2;
	if ( !XQueryExtension( m_pDisplay, "XInputExtension", &m_iInputOpcode, &event, &error ) ||
	     XIQueryVersion( m_pDisplay, &major, &minor ) != Success || major * 100 + minor < 202 )
	{
		throw SETouchBarError( "the X server has no XInput 2.2 for touches" );
	}
	if ( !XRRQueryExtension( m_pDisplay, &m_iRandrEvent, &error ) )
	{
		throw SETouchBarError( "the X server has no RandR" );
	}

	const int screen = DefaultScreen( m_pDisplay );
	Visual* visual = DefaultVisual( m_pDisplay, screen );
	if ( visual->c_class != TrueColor || DefaultDepth( m_pDisplay, screen ) < 24 )
	{
		throw SETouchBarError( "the screen does not have true color" );
	}
	m_iRedShift = ShiftOf( visual->red_mask );
	m_iGreenShift = ShiftOf( visual->green_mask );
	m_iBlueShift = ShiftOf( visual->blue_mask );

	m_iScale = ScaleOf( m_pDisplay );
	m_Monitor = MainMonitor( m_pDisplay );
	m_iWidth = m_Monitor.m_iWidth / m_iScale;
	const int height = SETOUCHBAR_STRIP_HEIGHT * m_iScale;

	// Room kept free at the bottom of the whole screen area, under this monitor only.
	const long bottom = DisplayHeight( m_pDisplay, screen ) - ( m_Monitor.m_iY + m_Monitor.m_iHeight ) + height;
	m_Window = MakeDock( m_Monitor.m_iX, m_Monitor.m_iY + m_Monitor.m_iHeight - height, m_Monitor.m_iWidth, height, "SE TouchBar",
	                     { 0, 0, 0, bottom, 0, 0, 0, 0, 0, 0, m_Monitor.m_iX, m_Monitor.m_iX + m_Monitor.m_iWidth - 1 } );

	unsigned char bits[XIMaskLen( XI_LASTEVENT )] = {};
	XIEventMask mask{ XIAllMasterDevices, sizeof( bits ), bits };
	XISetMask( bits, XI_TouchBegin );
	XISetMask( bits, XI_TouchUpdate );
	XISetMask( bits, XI_TouchEnd );
	XISetMask( bits, XI_ButtonPress );
	XISetMask( bits, XI_ButtonRelease );
	XISetMask( bits, XI_Motion );
	XISelectEvents( m_pDisplay, m_Window, &mask, 1 );
	XRRSelectInput( m_pDisplay, DefaultRootWindow( m_pDisplay ), RRScreenChangeNotifyMask );

	m_Gc = XCreateGC( m_pDisplay, m_Window, 0, nullptr );
	m_Picture.Make( m_pDisplay, static_cast<unsigned>( m_iWidth * m_iScale ), static_cast<unsigned>( height ) );
	XMapWindow( m_pDisplay, m_Window );
	XSync( m_pDisplay, False );
	ThrowIfLost();
	if ( _bBorder )
	{
		OpenBorder();
	}
}

Window SEScreenStrip::SEImpl::MakeDock( int _iX, int _iY, int _iWidth, int _iHeight, const char* _szName, std::vector<long> _Strut ) const
{
	Display* display = m_pDisplay;
	XSetWindowAttributes attributes{};
	attributes.background_pixel = BlackPixel( display, DefaultScreen( display ) );
	attributes.event_mask = ExposureMask | StructureNotifyMask;
	const Window window = XCreateWindow( display, DefaultRootWindow( display ), _iX, _iY, static_cast<unsigned>( _iWidth ), static_cast<unsigned>( _iHeight ), 0,
	                                     CopyFromParent, InputOutput, CopyFromParent, CWBackPixel | CWEventMask, &attributes );

	const auto atom = [display]( const char* _szName )
	{
		return XInternAtom( display, _szName, False );
	};
	const auto setAtoms = [&]( const char* _szProperty, std::vector<Atom> _Values )
	{
		XChangeProperty( display, window, atom( _szProperty ), XA_ATOM, 32, PropModeReplace, reinterpret_cast<unsigned char*>( _Values.data() ),
		                 static_cast<int>( _Values.size() ) );
	};
	const auto setCardinals = [&]( const char* _szProperty, std::vector<long> _Values )
	{
		XChangeProperty( display, window, atom( _szProperty ), XA_CARDINAL, 32, PropModeReplace, reinterpret_cast<unsigned char*>( _Values.data() ),
		                 static_cast<int>( _Values.size() ) );
	};

	XStoreName( display, window, _szName );
	XClassHint classHint{ const_cast<char*>( "setouchbar" ), const_cast<char*>( "SETouchBar" ) };
	XSetClassHint( display, window, &classHint );

	// Never takes the focus: no input hint, and no WM_TAKE_FOCUS.
	XWMHints hints{};
	hints.flags = InputHint;
	hints.input = False;
	XSetWMHints( display, window, &hints );

	XSizeHints size{};
	size.flags = PPosition | USPosition | PMinSize | PMaxSize;
	size.x = _iX;
	size.y = _iY;
	size.min_width = size.max_width = _iWidth;
	size.min_height = size.max_height = _iHeight;
	XSetWMNormalHints( display, window, &size );

	setAtoms( "_NET_WM_WINDOW_TYPE", { atom( "_NET_WM_WINDOW_TYPE_DOCK" ) } );
	setAtoms( "_NET_WM_STATE", { atom( "_NET_WM_STATE_STICKY" ), atom( "_NET_WM_STATE_ABOVE" ), atom( "_NET_WM_STATE_SKIP_TASKBAR" ),
	                             atom( "_NET_WM_STATE_SKIP_PAGER" ) } );
	setCardinals( "_NET_WM_DESKTOP", { 0xFFFFFFFFL } ); // all workspaces
	setCardinals( "_NET_WM_PID", { static_cast<long>( getpid() ) } );
	setCardinals( "_NET_WM_STRUT_PARTIAL", _Strut );
	setCardinals( "_NET_WM_STRUT", { _Strut[0], _Strut[1], _Strut[2], _Strut[3] } );
	return window;
}

void SEScreenStrip::SEImpl::Put()
{
	m_Picture.Put( m_pDisplay, m_Window, m_Gc );
	XSync( m_pDisplay, False ); // the server is done with the pixels before the next frame changes them
}

SEMonitor SEScreenStrip::SEImpl::FreeRoom() const
{
	Display* display = m_pDisplay;
	const Window root = DefaultRootWindow( display );
	const auto earlierBorder = [&]
	{
		for ( const long client : ReadNumbers( display, root, "_NET_CLIENT_LIST", XA_WINDOW ) )
		{
			char* name = nullptr;
			const bool ours = XFetchName( display, static_cast<Window>( client ), &name ) && name && std::strcmp( name, SETOUCHBAR_BORDER_NAME ) == 0;
			if ( name )
			{
				XFree( name );
			}
			if ( ours )
			{
				return true;
			}
		}
		return false;
	};
	const auto workArea = [&]
	{
		const std::vector<long> desktop = ReadNumbers( display, root, "_NET_CURRENT_DESKTOP", XA_CARDINAL );
		const std::vector<long> areas = ReadNumbers( display, root, "_NET_WORKAREA", XA_CARDINAL );
		const std::size_t at = 4 * static_cast<std::size_t>( desktop.empty() ? 0 : desktop[0] );
		return areas.size() >= at + 4 ? std::vector<long>( areas.begin() + static_cast<long>( at ), areas.begin() + static_cast<long>( at ) + 4 ) : areas;
	};

	// The window manager takes a moment to give back the room of a border that was just closed.
	std::vector<long> area = workArea();
	for ( int i = 0; i < SETOUCHBAR_SETTLE_STEPS; ++i )
	{
		std::this_thread::sleep_for( std::chrono::milliseconds( SETOUCHBAR_SETTLE_STEP ) );
		const std::vector<long> now = workArea();
		if ( now == area && !earlierBorder() )
		{
			break;
		}
		area = now;
	}

	SEMonitor room = m_Monitor;
	if ( area.size() == 4 )
	{
		const int left = std::max( m_Monitor.m_iX, static_cast<int>( area[0] ) ), top = std::max( m_Monitor.m_iY, static_cast<int>( area[1] ) );
		const int right = std::min( m_Monitor.m_iX + m_Monitor.m_iWidth, static_cast<int>( area[0] + area[2] ) );
		if ( right > left && top < m_Monitor.m_iY + m_Monitor.m_iHeight )
		{
			room = { left, top, right - left, m_Monitor.m_iY + m_Monitor.m_iHeight - top };
		}
	}
	return room;
}

// The top goes all the way across, and the sides from there down to the strip, inside
// what the desktop keeps for itself, such as GNOME's top bar and the dock.
void SEScreenStrip::SEImpl::OpenBorder()
{
	const SEMonitor room = FreeRoom();
	const int thick = SETOUCHBAR_STRIP_HEIGHT * m_iScale;
	const int stripTop = m_Monitor.m_iY + m_Monitor.m_iHeight - thick;
	const int sideHeight = stripTop - ( room.m_iY + thick );
	if ( sideHeight < thick || room.m_iWidth < 3 * thick )
	{
		return; // no room for it
	}
	const long rootWidth = DisplayWidth( m_pDisplay, DefaultScreen( m_pDisplay ) );
	const int right = room.m_iX + room.m_iWidth;
	m_Sides.resize( 3 );
	m_Sides[0].m_iX = room.m_iX;
	m_Sides[0].m_iY = room.m_iY + thick;
	m_Sides[0].m_iWidth = thick;
	m_Sides[0].m_iHeight = sideHeight;
	m_Sides[1].m_iX = room.m_iX;
	m_Sides[1].m_iY = room.m_iY;
	m_Sides[1].m_iWidth = room.m_iWidth;
	m_Sides[1].m_iHeight = thick;
	m_Sides[2].m_iX = right - thick;
	m_Sides[2].m_iY = room.m_iY + thick;
	m_Sides[2].m_iWidth = thick;
	m_Sides[2].m_iHeight = sideHeight;
	const long sideTop = m_Sides[0].m_iY, sideBottom = stripTop - 1;
	const std::vector<long> struts[] = {
		{ room.m_iX + thick, 0, 0, 0, sideTop, sideBottom, 0, 0, 0, 0, 0, 0 },
		{ 0, 0, room.m_iY + thick, 0, 0, 0, 0, 0, room.m_iX, right - 1, 0, 0 },
		{ 0, rootWidth - ( right - thick ), 0, 0, 0, 0, sideTop, sideBottom, 0, 0, 0, 0 } };

	for ( std::size_t i = 0; i < m_Sides.size(); ++i )
	{
		SESide& side = m_Sides[i];
		side.m_Window = MakeDock( side.m_iX, side.m_iY, side.m_iWidth, side.m_iHeight, SETOUCHBAR_BORDER_NAME, struts[i] );
		side.m_iBarWidth = ( side.m_iWidth + m_iScale - 1 ) / m_iScale;
		side.m_iBarHeight = ( side.m_iHeight + m_iScale - 1 ) / m_iScale;
		side.m_Picture.Make( m_pDisplay, static_cast<unsigned>( side.m_iWidth ), static_cast<unsigned>( side.m_iHeight ) );
	}
	m_Ring = { m_iWidth, m_Sides[0].m_iBarHeight + 2 * SETOUCHBAR_STRIP_HEIGHT };

	// Where each side starts in the ring. The top starts where the left side does, and its
	// right end meets the right side, so that both corners match; the ring is as wide as the
	// strip, which goes on under the dock, and the top skips that much after its left corner.
	const int skip = m_iWidth - m_Sides[1].m_iBarWidth;
	for ( std::size_t i = 0; i < m_Sides.size(); ++i )
	{
		SESide& side = m_Sides[i];
		for ( int y = 0; y < side.m_iBarHeight; ++y )
		{
			for ( int x = 0; x < side.m_iBarWidth; ++x )
			{
				SERing::SESpot at{ 0, 0 };
				if ( i == 0 )
				{
					at = m_Ring.InPicture( x, SETOUCHBAR_STRIP_HEIGHT + y );
				}
				else if ( i == 1 )
				{
					at = m_Ring.InPicture( std::min( x < SETOUCHBAR_STRIP_HEIGHT ? x : x + skip, m_iWidth - 1 ), y );
				}
				else
				{
					at = m_Ring.InPicture( std::min( m_iWidth - side.m_iBarWidth + x, m_iWidth - 1 ), SETOUCHBAR_STRIP_HEIGHT + y );
				}
				side.m_Sources.push_back( static_cast<std::size_t>( at.m_iY ) * static_cast<std::size_t>( m_Ring.Length() ) + static_cast<std::size_t>( at.m_iX ) );
			}
		}
		XMapWindow( m_pDisplay, side.m_Window );
	}
	XSync( m_pDisplay, False );
	ThrowIfLost();
}

void SEScreenStrip::SEImpl::PutBorder()
{
	for ( const SESide& side : m_Sides )
	{
		side.m_Picture.Put( m_pDisplay, side.m_Window, m_Gc );
	}
	XSync( m_pDisplay, False );
}

void SEScreenStrip::SEImpl::HandleEvents()
{
	while ( !m_bLost && XPending( m_pDisplay ) > 0 )
	{
		XEvent event;
		XNextEvent( m_pDisplay, &event );
		if ( event.type == GenericEvent && event.xcookie.extension == m_iInputOpcode && XGetEventData( m_pDisplay, &event.xcookie ) )
		{
			HandleInput( static_cast<XIDeviceEvent*>( event.xcookie.data ), event.xcookie.evtype );
			XFreeEventData( m_pDisplay, &event.xcookie );
		}
		else if ( event.type == Expose && event.xexpose.count == 0 )
		{
			if ( event.xexpose.window == m_Window )
			{
				Put();
			}
			else
			{
				PutBorder();
			}
		}
		else if ( event.type == m_iRandrEvent + RRScreenChangeNotify )
		{
			XRRUpdateConfiguration( &event );
			if ( !( MainMonitor( m_pDisplay ) == m_Monitor ) || ScaleOf( m_pDisplay ) != m_iScale )
			{
				throw SETouchBarError( "the screen changed" ); // to open again at the new size
			}
		}
	}
	ThrowIfLost();
}

void SEScreenStrip::SEImpl::HandleInput( XIDeviceEvent* _pEvent, int _iType )
{
	switch ( _iType )
	{
	case XI_TouchBegin:
		m_Fingers[static_cast<unsigned>( _pEvent->detail )] = m_iNextFinger;
		Add( SETouch::Down, m_iNextFinger, _pEvent->event_x );
		m_iNextFinger = m_iNextFinger == 1 << 30 ? SETOUCHBAR_MOUSE + 1 : m_iNextFinger + 1;
		break;
	case XI_TouchUpdate:
	case XI_TouchEnd:
	{
		const auto found = m_Fingers.find( static_cast<unsigned>( _pEvent->detail ) );
		if ( found == m_Fingers.end() )
		{
			break;
		}
		Add( _iType == XI_TouchEnd ? SETouch::Up : SETouch::Move, found->second, _pEvent->event_x );
		if ( _iType == XI_TouchEnd )
		{
			m_Fingers.erase( found );
		}
		break;
	}
	case XI_ButtonPress:
	case XI_ButtonRelease:
	case XI_Motion:
		// A touch that X also turned into a click is already counted.
		if ( _pEvent->flags & XIPointerEmulated )
		{
			break;
		}
		if ( _iType == XI_ButtonPress && _pEvent->detail == 1 && !m_bMouseDown )
		{
			m_bMouseDown = true;
			Add( SETouch::Down, SETOUCHBAR_MOUSE, _pEvent->event_x );
		}
		else if ( _iType == XI_ButtonRelease && _pEvent->detail == 1 && m_bMouseDown )
		{
			m_bMouseDown = false;
			Add( SETouch::Up, SETOUCHBAR_MOUSE, _pEvent->event_x );
		}
		else if ( _iType == XI_Motion && m_bMouseDown )
		{
			Add( SETouch::Move, SETOUCHBAR_MOUSE, _pEvent->event_x );
		}
		break;
	default:
		break;
	}
}

void SEScreenStrip::SEImpl::Add( SETouch::eSEKind _Kind, int _iFinger, double _dX )
{
	SETouch touch;
	touch.m_Kind = _Kind;
	touch.m_iFinger = _iFinger;
	touch.m_iX = std::clamp( static_cast<int>( _dX ) / m_iScale, 0, m_iWidth - 1 );
	m_Touches.push_back( touch );
}

SEScreenStrip::SEScreenStrip( bool _bBorder ) : m_pImpl( std::make_unique<SEImpl>() )
{
	m_pImpl->Open( _bBorder );
}

SEScreenStrip::~SEScreenStrip() = default;

void SEScreenStrip::AllowThreads()
{
	XInitThreads();
}

int SEScreenStrip::Width() const
{
	return m_pImpl->m_iWidth;
}

int SEScreenStrip::Height() const
{
	return SETOUCHBAR_STRIP_HEIGHT;
}

void SEScreenStrip::Draw( const SEColor* _pPixels )
{
	SEImpl& impl = *m_pImpl;
	impl.ThrowIfLost();
	const int width = impl.m_iWidth;
	impl.m_Picture.Paint( impl.m_iScale, [&]( int _iX, int _iY ) { return impl.Value( _pPixels[static_cast<std::size_t>( _iY ) * width + _iX] ); } );
	impl.Put();
	impl.ThrowIfLost();
}

SERing SEScreenStrip::Border() const
{
	return m_pImpl->m_Sides.empty() ? SERing{} : m_pImpl->m_Ring;
}

void SEScreenStrip::DrawBorder( const SECanvas& _Picture )
{
	SEImpl& impl = *m_pImpl;
	impl.ThrowIfLost();
	for ( SEImpl::SESide& side : impl.m_Sides )
	{
		const int width = side.m_iBarWidth;
		side.m_Picture.Paint( impl.m_iScale,
		                      [&]( int _iX, int _iY )
		                      { return impl.Value( _Picture.m_Pixels[side.m_Sources[static_cast<std::size_t>( _iY ) * width + _iX]] ); } );
	}
	impl.PutBorder();
	impl.ThrowIfLost();
}

bool SEScreenStrip::NextTouch( SETouch* _pTouch, int _iTimeoutMs )
{
	SEImpl& impl = *m_pImpl;
	const auto until = std::chrono::steady_clock::now() + std::chrono::milliseconds( std::max( 0, _iTimeoutMs ) );
	for ( ;; )
	{
		impl.HandleEvents();
		if ( !impl.m_Touches.empty() )
		{
			*_pTouch = impl.m_Touches.front();
			impl.m_Touches.pop_front();
			return true;
		}
		// Rounded up, so as not to give up a little before the time.
		const auto left = std::chrono::ceil<std::chrono::milliseconds>( until - std::chrono::steady_clock::now() ).count();
		if ( left <= 0 )
		{
			return false;
		}
		pollfd wait{ ConnectionNumber( impl.m_pDisplay ), POLLIN, 0 };
		if ( poll( &wait, 1, static_cast<int>( left ) ) > 0 && ( wait.revents & ( POLLHUP | POLLERR ) ) )
		{
			impl.m_bLost = true;
			impl.ThrowIfLost();
		}
	}
}
