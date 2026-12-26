// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <atomic>
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#include <fcntl.h>
#include <signal.h>
#include <sys/file.h>
#include <sys/wait.h>
#include <unistd.h>

#include <App/Linux/SETrayIcon.h>
#include <Bar/Linux/SEScreenStrip.h>
#include <Bar/SEBarController.h>
#include <Modes/SEModeLibrary.h>
#include <Music/SEMusicAnalyzer.h>

// SE TouchBar: a strip of colorful keys along the bottom of the screen.

namespace
{

const char SETOUCHBAR_SETTINGS_FILE[] = "settings.ini";
const char SETOUCHBAR_APPS_FILE[] = "apps.ini";
const char SETOUCHBAR_LOCK_FILE[] = "running.lock";
const long long SETOUCHBAR_DEMO_STEP = 5000; // ms for each mode, as on Windows

/// The app: the strip, its settings, the tray icon, and the signals that stop it.
class SETouchBarApp
{
public:
	explicit SETouchBarApp( const std::filesystem::path& _Folder );

	/// Shows the strip until Quit, Ctrl+C or SIGTERM. Returns the exit code.
	int Run( const std::string& _ModeId );

private:
	void ReadSettings();
	void WriteSettings() const;

	/// Does what was chosen in the tray menu. Returns false to quit.
	bool Command( eSETrayCommand _Command, const std::string& _ModeId );

	void StartDemo();
	void StepDemo();
	void EndDemo( bool _bGoBack );

	const std::filesystem::path m_Folder;
	SEBarSettings m_Settings;
	SEModeLibrary m_Modes;
	SEMusicAnalyzer m_Music;
	std::filesystem::path m_AppsFile;
	std::unique_ptr<SEBarController> m_pBar;
	std::unique_ptr<SETrayIcon> m_pTray;
	std::atomic<bool> m_bLost{ false }, m_bModeChanged{ false }, m_bRunning{ false }, m_bDemo{ false };
	std::mutex m_Mutex;                                             // of the commands
	std::vector<std::pair<eSETrayCommand, std::string>> m_Commands; // from the tray's thread
	std::vector<std::string> m_DemoModes;
	std::string m_BeforeDemo;
	int m_iDemoStep = -1;
	std::chrono::steady_clock::time_point m_NextDemoStep;
};

// Runs a program of the desktop, without waiting for it.
void RunProgram( const std::vector<std::string>& _Arguments )
{
	std::vector<char*> arguments;
	for ( const std::string& argument : _Arguments )
	{
		arguments.push_back( const_cast<char*>( argument.c_str() ) );
	}
	arguments.push_back( nullptr );
	const pid_t child = fork();
	if ( child == 0 )
	{
		// A grandchild, so that nobody has to wait for it.
		if ( fork() == 0 )
		{
			execvp( arguments[0], arguments.data() );
		}
		_exit( 0 );
	}
	if ( child > 0 )
	{
		waitpid( child, nullptr, 0 );
	}
}

// Opens a file or folder in the program the desktop uses for it.
void OpenWithDesktop( const std::filesystem::path& _Path )
{
	RunProgram( { "xdg-open", _Path.string() } );
}

// Says it in the terminal and, for people who started the app from its icon, on the desktop.
void Tell( const std::string& _Text )
{
	std::fprintf( stderr, "setouchbar: %s\n", _Text.c_str() );
	RunProgram( { "notify-send", "-i", "setouchbar", "SE TouchBar", _Text } );
}

std::filesystem::path ConfigFolder()
{
	const char* config = std::getenv( "XDG_CONFIG_HOME" );
	if ( config && *config == '/' )
	{
		return std::filesystem::path( config ) / "setouchbar";
	}
	const char* home = std::getenv( "HOME" );
	return std::filesystem::path( home && *home ? home : "." ) / ".config" / "setouchbar";
}

// The apps file is the user's to edit: the first time, start from the one beside the program.
std::filesystem::path AppsFile( const std::filesystem::path& _Folder )
{
	const std::filesystem::path file = _Folder / SETOUCHBAR_APPS_FILE;
	std::error_code error;
	if ( !std::filesystem::exists( file, error ) )
	{
		const std::filesystem::path program = std::filesystem::read_symlink( "/proc/self/exe", error );
		std::filesystem::copy_file( program.parent_path() / SETOUCHBAR_APPS_FILE, file, error );
	}
	return file;
}

SETouchBarApp::SETouchBarApp( const std::filesystem::path& _Folder ) : m_Folder( _Folder ), m_Modes( _Folder / "modes" )
{
	SEBarControllerDescriptor descriptor;
	descriptor.m_pSettings = &m_Settings;
	descriptor.m_pModes = &m_Modes;
	descriptor.m_pMusic = &m_Music;
	m_AppsFile = AppsFile( _Folder );
	descriptor.m_AppsFile = m_AppsFile;
	descriptor.m_fnOpen = [this]
	{
		return std::make_unique<SEScreenStrip>( m_Settings.m_Border );
	};
	descriptor.m_fnOnLost = [this]
	{
		m_bLost = true;
	};
	descriptor.m_fnOnMode = [this]
	{
		m_bModeChanged = true;
	};
	m_pBar = std::make_unique<SEBarController>( &descriptor );
}

bool SETouchBarApp::Command( eSETrayCommand _Command, const std::string& _ModeId )
{
	switch ( _Command )
	{
	case eSETrayCommand::Toggle:
		EndDemo( true );
		if ( m_bRunning )
		{
			m_pBar->Stop(); // takes the strip away, and gives its room back
		}
		else
		{
			m_bLost = false;
			m_pBar->Start();
		}
		m_bRunning = !m_bRunning;
		break;
	case eSETrayCommand::ChooseMode:
		EndDemo( false );
		m_Modes.Select( _ModeId );
		break;
	case eSETrayCommand::NextMode:
		EndDemo( false );
		m_Modes.Next();
		break;
	case eSETrayCommand::Demo:
		if ( m_iDemoStep >= 0 )
		{
			EndDemo( true );
		}
		else if ( m_bRunning )
		{
			StartDemo();
		}
		break;
	case eSETrayCommand::FunctionKeys:
		m_Settings.m_FunctionKeysFirst = !m_Settings.m_FunctionKeysFirst;
		break;
	case eSETrayCommand::AppControls:
		m_Settings.m_AppControls = !m_Settings.m_AppControls;
		break;
	case eSETrayCommand::Border:
		m_Settings.m_Border = !m_Settings.m_Border;
		if ( m_bRunning ) // open it again the other way
		{
			m_pBar->Stop();
			m_pBar->Start();
		}
		break;
	case eSETrayCommand::EditApps:
		OpenWithDesktop( m_AppsFile );
		break;
	case eSETrayCommand::OpenModes:
		OpenWithDesktop( m_Modes.Folder() );
		break;
	case eSETrayCommand::Quit:
		return false;
	}
	WriteSettings();
	m_pTray->Refresh();
	return true;
}

void SETouchBarApp::StartDemo()
{
	m_BeforeDemo = m_Modes.CurrentId();
	m_DemoModes.clear();
	for ( const SEModeEntry& entry : m_Modes.List() )
	{
		if ( entry.m_bBuiltIn )
		{
			m_DemoModes.push_back( entry.m_Id );
		}
	}
	m_Settings.m_StayBright = true;
	m_bDemo = true;
	StepDemo();
}

void SETouchBarApp::StepDemo()
{
	if ( ++m_iDemoStep >= static_cast<int>( m_DemoModes.size() ) )
	{
		EndDemo( true );
		return;
	}
	m_Modes.Select( m_DemoModes[static_cast<std::size_t>( m_iDemoStep )] );
	m_NextDemoStep = std::chrono::steady_clock::now() + std::chrono::milliseconds( SETOUCHBAR_DEMO_STEP );
	m_pTray->Refresh();
}

void SETouchBarApp::EndDemo( bool _bGoBack )
{
	if ( m_iDemoStep < 0 )
	{
		return;
	}
	m_iDemoStep = -1;
	m_bDemo = false;
	m_Settings.m_StayBright = false;
	if ( _bGoBack )
	{
		m_Modes.Select( m_BeforeDemo );
	}
	m_pTray->Refresh();
}

void SETouchBarApp::ReadSettings()
{
	std::map<std::string, std::string> values;
	std::ifstream file( m_Folder / SETOUCHBAR_SETTINGS_FILE );
	for ( std::string line; std::getline( file, line ); )
	{
		const auto equals = line.find( '=' );
		if ( equals != std::string::npos )
		{
			values[line.substr( 0, equals )] = line.substr( equals + 1 );
		}
	}
	m_Settings.m_FunctionKeysFirst = values["FunctionKeysFirst"] == "1";
	m_Settings.m_AppControls = values["AppControls"] != "0";
	m_Settings.m_Border = values["Border"] == "1";
	m_Modes.Select( values.count( "ModeId" ) ? values["ModeId"] : SEModeLibrary::BuiltInId( 0 ) );
}

void SETouchBarApp::WriteSettings() const
{
	std::error_code error;
	std::filesystem::create_directories( m_Folder, error );
	const std::filesystem::path file = m_Folder / SETOUCHBAR_SETTINGS_FILE, draft = m_Folder / ( std::string( SETOUCHBAR_SETTINGS_FILE ) + ".new" );
	{
		std::ofstream out( draft, std::ios::trunc );
		// Not a mode the demo shows: the one it goes back to.
		out << "ModeId=" << ( m_iDemoStep >= 0 ? m_BeforeDemo : m_Modes.CurrentId() ) << "\n"
		    << "FunctionKeysFirst=" << ( m_Settings.m_FunctionKeysFirst ? 1 : 0 ) << "\n"
		    << "AppControls=" << ( m_Settings.m_AppControls ? 1 : 0 ) << "\n"
		    << "Border=" << ( m_Settings.m_Border ? 1 : 0 ) << "\n";
		if ( !out )
		{
			return;
		}
	}
	std::filesystem::rename( draft, file, error ); // all at once, so a crash leaves the old one
}

int SETouchBarApp::Run( const std::string& _ModeId )
{
	ReadSettings();
	if ( !_ModeId.empty() )
	{
		if ( !m_Modes.Find( _ModeId ).m_Style )
		{
			std::fprintf( stderr, "setouchbar: there is no mode \"%s\". These are:\n", _ModeId.c_str() );
			for ( const SEModeEntry& entry : m_Modes.List() )
			{
				std::fprintf( stderr, "  %s\n", entry.m_Id.c_str() );
			}
			return 2;
		}
		m_Modes.Select( _ModeId );
	}
	WriteSettings();

	sigset_t signals;
	sigemptyset( &signals );
	sigaddset( &signals, SIGINT );
	sigaddset( &signals, SIGTERM );
	sigaddset( &signals, SIGHUP );

	SETrayIconDescriptor tray;
	tray.m_pModes = &m_Modes;
	tray.m_pSettings = &m_Settings;
	tray.m_fnState = [this]
	{
		return SETrayState{ m_bRunning, m_bDemo };
	};
	tray.m_fnCommand = [this]( eSETrayCommand _Command, const std::string& _ModeId )
	{
		std::lock_guard<std::mutex> lock( m_Mutex );
		m_Commands.emplace_back( _Command, _ModeId );
	};
	m_pTray = std::make_unique<SETrayIcon>( &tray );

	m_pBar->Start();
	m_bRunning = true;
	for ( long long tick = 0;; ++tick )
	{
		const timespec wait{ 0, 100 * 1000 * 1000 };
		if ( sigtimedwait( &signals, nullptr, &wait ) > 0 )
		{
			break;
		}
		std::vector<std::pair<eSETrayCommand, std::string>> commands;
		{
			std::lock_guard<std::mutex> lock( m_Mutex );
			commands.swap( m_Commands );
		}
		bool quit = false;
		for ( const auto& [command, mode] : commands )
		{
			quit = quit || !Command( command, mode );
		}
		if ( quit )
		{
			break;
		}
		if ( m_bLost.exchange( false ) )
		{
			// Stopped, but the tray can start it again.
			std::fprintf( stderr, "setouchbar: the screen went away\n" );
			EndDemo( true );
			m_pBar->Stop();
			m_bRunning = false;
			m_pTray->Refresh();
		}
		if ( m_bModeChanged.exchange( false ) )
		{
			EndDemo( false ); // chosen on the bar
			WriteSettings();
			m_pTray->Refresh();
		}
		if ( m_iDemoStep >= 0 && std::chrono::steady_clock::now() >= m_NextDemoStep )
		{
			StepDemo();
		}
		if ( tick % 10 == 0 && m_Modes.Refresh() )
		{
			m_pTray->Refresh(); // the user's own mode files
		}
	}
	EndDemo( true );
	WriteSettings();
	m_pTray.reset();
	m_pBar->Stop();
	return 0;
}

} // namespace

int main( int _iCount, char** _pArguments )
{
	const std::string mode = _iCount > 1 ? _pArguments[1] : "";
	if ( _iCount == 2 && mode == "--version" )
	{
		std::puts( "SE TouchBar " SETOUCHBAR_VERSION );
		return 0;
	}
	if ( _iCount > 2 || ( !mode.empty() && mode[0] == '-' ) )
	{
		std::fprintf( stderr, "Usage: %s [mode id | --version]\nShows a strip of keys along the bottom of the screen.\n", _pArguments[0] );
		return 2;
	}
	SEScreenStrip::AllowThreads(); // the bar and the keys use X from their own threads

	// Only the main thread hears these; every thread made from here on inherits that.
	sigset_t signals;
	sigemptyset( &signals );
	sigaddset( &signals, SIGINT );
	sigaddset( &signals, SIGTERM );
	sigaddset( &signals, SIGHUP );
	pthread_sigmask( SIG_BLOCK, &signals, nullptr );

	const std::filesystem::path folder = ConfigFolder();
	std::error_code error;
	std::filesystem::create_directories( folder / "modes", error );
	const int lock = open( ( folder / SETOUCHBAR_LOCK_FILE ).c_str(), O_RDWR | O_CREAT | O_CLOEXEC, 0600 );
	if ( lock < 0 || flock( lock, LOCK_EX | LOCK_NB ) != 0 )
	{
		Tell( lock < 0 ? std::strerror( errno ) : "It is already running. Look for its icon in the top bar." );
		return 1;
	}
	const char* session = std::getenv( "XDG_SESSION_TYPE" );
	if ( session && std::strcmp( session, "wayland" ) == 0 )
	{
		Tell( "This is a Wayland session, where the keys may not work. Sign out and choose an X11 (Xorg) session." );
	}
	SETouchBarApp app( folder );
	return app.Run( mode );
}
