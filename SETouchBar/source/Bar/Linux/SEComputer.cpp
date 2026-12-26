// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <climits>
#include <mutex>
#include <string>

#include <unistd.h>
#include <X11/XF86keysym.h>
#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/extensions/XTest.h>
#include <X11/extensions/scrnsaver.h>
#include <X11/keysym.h>
#include <dbus/dbus.h>
#undef None // X's word for 0, which eSEKeyCode also uses

#include <Bar/SEComputer.h>

namespace
{

// One connection to the X server for all of these, which may be called from any thread.
struct SEConnection
{
	std::mutex m_Mutex;
	Display* m_pDisplay = nullptr;
	bool m_bLost = false;
};

SEConnection& Connection()
{
	static SEConnection connection;
	return connection;
}

int IgnoreError( Display*, XErrorEvent* )
{
	return 0; // a window that closed while we looked at it
}

void OnLost( Display*, void* )
{
	Connection().m_bLost = true; // returning lets Xlib carry on instead of exiting
}

// Call with the mutex held. Nothing if there is no screen.
Display* Open()
{
	SEConnection& connection = Connection();
	if ( connection.m_bLost )
	{
		connection.m_pDisplay = nullptr; // Xlib cannot close a lost one safely, so it is left
		connection.m_bLost = false;
	}
	if ( !connection.m_pDisplay )
	{
		connection.m_pDisplay = XOpenDisplay( nullptr );
		if ( connection.m_pDisplay )
		{
			XSetErrorHandler( IgnoreError );
			XSetIOErrorExitHandler( connection.m_pDisplay, OnLost, nullptr );
		}
	}
	return connection.m_pDisplay;
}

KeySym KeySymOf( eSEKeyCode _Key )
{
	const int code = static_cast<int>( _Key );
	if ( code >= 'A' && code <= 'Z' )
	{
		return XK_a + ( code - 'A' );
	}
	if ( code >= '0' && code <= '9' )
	{
		return XK_0 + ( code - '0' );
	}
	const int f1 = static_cast<int>( eSEKeyCode::F1 );
	if ( code >= f1 && code < f1 + 24 )
	{
		return XK_F1 + ( code - f1 );
	}
	switch ( _Key )
	{
	case eSEKeyCode::Backspace:
		return XK_BackSpace;
	case eSEKeyCode::Tab:
		return XK_Tab;
	case eSEKeyCode::Enter:
		return XK_Return;
	case eSEKeyCode::Shift:
		return XK_Shift_L;
	case eSEKeyCode::Control:
		return XK_Control_L;
	case eSEKeyCode::Alt:
		return XK_Alt_L;
	case eSEKeyCode::Escape:
		return XK_Escape;
	case eSEKeyCode::Space:
		return XK_space;
	case eSEKeyCode::PageUp:
		return XK_Prior;
	case eSEKeyCode::PageDown:
		return XK_Next;
	case eSEKeyCode::End:
		return XK_End;
	case eSEKeyCode::Home:
		return XK_Home;
	case eSEKeyCode::Left:
		return XK_Left;
	case eSEKeyCode::Up:
		return XK_Up;
	case eSEKeyCode::Right:
		return XK_Right;
	case eSEKeyCode::Down:
		return XK_Down;
	case eSEKeyCode::Insert:
		return XK_Insert;
	case eSEKeyCode::Delete:
		return XK_Delete;
	case eSEKeyCode::System:
		return XK_Super_L;
	// GNOME acts on these itself, with its own volume display.
	case eSEKeyCode::VolumeMute:
		return XF86XK_AudioMute;
	case eSEKeyCode::VolumeDown:
		return XF86XK_AudioLowerVolume;
	case eSEKeyCode::VolumeUp:
		return XF86XK_AudioRaiseVolume;
	case eSEKeyCode::MediaNext:
		return XF86XK_AudioNext;
	case eSEKeyCode::MediaPrevious:
		return XF86XK_AudioPrev;
	case eSEKeyCode::MediaPlay:
		return XF86XK_AudioPlay;
	case eSEKeyCode::Plus:
		return XK_equal; // the key, as on Windows, not the shifted letter
	case eSEKeyCode::Minus:
		return XK_minus;
	case eSEKeyCode::Slash:
		return XK_slash;
	case eSEKeyCode::Backquote:
		return XK_grave;
	case eSEKeyCode::LeftBracket:
		return XK_bracketleft;
	case eSEKeyCode::RightBracket:
		return XK_bracketright;
	default:
		return NoSymbol;
	}
}

bool ReadCardinal( Display* _pDisplay, Window _Window, const char* _szProperty, unsigned long* _pValue )
{
	Atom type = 0;
	int format = 0;
	unsigned long count = 0, after = 0;
	unsigned char* data = nullptr;
	const Atom property = XInternAtom( _pDisplay, _szProperty, False );
	const bool ok =
	    XGetWindowProperty( _pDisplay, _Window, property, 0, 1, False, AnyPropertyType, &type, &format, &count, &after, &data ) == Success && data &&
	    count == 1 && format == 32;
	if ( ok )
	{
		*_pValue = *reinterpret_cast<unsigned long*>( data ); // Xlib hands 32-bit values over as longs
	}
	if ( data )
	{
		XFree( data );
	}
	return ok;
}

std::string ProgramOf( pid_t _Pid )
{
	char path[PATH_MAX];
	const std::string link = "/proc/" + std::to_string( _Pid ) + "/exe";
	const ssize_t size = readlink( link.c_str(), path, sizeof( path ) - 1 );
	if ( size <= 0 )
	{
		return "";
	}
	const std::string full( path, static_cast<std::size_t>( size ) );
	return full.substr( full.find_last_of( '/' ) + 1 );
}

void StepBrightness( const char* _szMethod )
{
	DBusError error;
	dbus_error_init( &error );
	DBusConnection* bus = dbus_bus_get_private( DBUS_BUS_SESSION, &error );
	if ( !bus )
	{
		dbus_error_free( &error );
		return;
	}
	dbus_connection_set_exit_on_disconnect( bus, FALSE );
	DBusMessage* call = dbus_message_new_method_call( "org.gnome.SettingsDaemon.Power", "/org/gnome/SettingsDaemon/Power",
	                                                  "org.gnome.SettingsDaemon.Power.Screen", _szMethod );
	if ( call )
	{
		DBusMessage* reply = dbus_connection_send_with_reply_and_block( bus, call, 1000, &error );
		if ( reply )
		{
			dbus_message_unref( reply );
		}
		dbus_message_unref( call );
	}
	dbus_error_free( &error );
	dbus_connection_close( bus );
	dbus_connection_unref( bus );
}

} // namespace

namespace SEComputer
{

void SendKey( eSEKeyCode _Key, bool _bDown )
{
	std::lock_guard<std::mutex> lock( Connection().m_Mutex );
	Display* display = Open();
	const KeySym symbol = KeySymOf( _Key );
	const KeyCode code = display && symbol != NoSymbol ? XKeysymToKeycode( display, symbol ) : 0;
	if ( code == 0 )
	{
		return;
	}
	XTestFakeKeyEvent( display, code, _bDown ? True : False, CurrentTime );
	XFlush( display );
}

void ChangeBrightness( int _iStep )
{
	// GNOME's own steps, shown the way its keys show them; no root needed.
	StepBrightness( _iStep > 0 ? "StepUp" : "StepDown" );
}

bool CanChangeBrightness()
{
	return true; // GNOME is not asked yet
}

std::string ForegroundProgram()
{
	std::lock_guard<std::mutex> lock( Connection().m_Mutex );
	Display* display = Open();
	unsigned long window = 0, pid = 0;
	if ( !display || !ReadCardinal( display, DefaultRootWindow( display ), "_NET_ACTIVE_WINDOW", &window ) || window == 0 )
	{
		return "";
	}
	if ( ReadCardinal( display, window, "_NET_WM_PID", &pid ) && pid > 0 )
	{
		if ( std::string name = ProgramOf( static_cast<pid_t>( pid ) ); !name.empty() )
		{
			return name;
		}
	}
	// In a sandbox the pid means nothing here, but the class still names the program.
	XClassHint hint{};
	std::string name;
	if ( XGetClassHint( display, window, &hint ) )
	{
		if ( hint.res_name )
		{
			name = hint.res_name;
		}
		XFree( hint.res_name );
		XFree( hint.res_class );
	}
	return name;
}

long long IdleTime()
{
	std::lock_guard<std::mutex> lock( Connection().m_Mutex );
	Display* display = Open();
	XScreenSaverInfo* info = display ? XScreenSaverAllocInfo() : nullptr;
	long long idle = 0;
	if ( info && XScreenSaverQueryInfo( display, DefaultRootWindow( display ), info ) )
	{
		idle = static_cast<long long>( info->idle );
	}
	if ( info )
	{
		XFree( info );
	}
	return idle;
}

} // namespace SEComputer
