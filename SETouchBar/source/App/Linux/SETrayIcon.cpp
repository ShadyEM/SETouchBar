// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <chrono>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include <unistd.h>
#include <dbus/dbus.h>

#include <App/Linux/SETrayIcon.h>

namespace
{

const char SETOUCHBAR_ITEM_PATH[] = "/StatusNotifierItem";
const char SETOUCHBAR_MENU_PATH[] = "/MenuBar";
const char SETOUCHBAR_ITEM[] = "org.kde.StatusNotifierItem";
const char SETOUCHBAR_MENU[] = "com.canonical.dbusmenu";
const char SETOUCHBAR_WATCHER[] = "org.kde.StatusNotifierWatcher";
const char SETOUCHBAR_PROPERTIES[] = "org.freedesktop.DBus.Properties";
const unsigned char SETOUCHBAR_ICON_FILE[] = {
#include <SEIconFile.inc>
};

const char SETOUCHBAR_INTROSPECTION[] = R"SETOUCHBAR(<!DOCTYPE node PUBLIC "-//freedesktop//DTD D-BUS Object Introspection 1.0//EN"
 "http://www.freedesktop.org/standards/dbus/1.0/introspect.dtd">
<node>
 <interface name="org.kde.StatusNotifierItem">
  <method name="Activate"><arg type="i" direction="in"/><arg type="i" direction="in"/></method>
  <method name="SecondaryActivate"><arg type="i" direction="in"/><arg type="i" direction="in"/></method>
  <method name="ContextMenu"><arg type="i" direction="in"/><arg type="i" direction="in"/></method>
  <method name="Scroll"><arg type="i" direction="in"/><arg type="s" direction="in"/></method>
  <signal name="NewIcon"/><signal name="NewToolTip"/><signal name="NewStatus"><arg type="s"/></signal>
  <property name="Category" type="s" access="read"/><property name="Id" type="s" access="read"/>
  <property name="Title" type="s" access="read"/><property name="Status" type="s" access="read"/>
  <property name="WindowId" type="i" access="read"/><property name="IconName" type="s" access="read"/>
  <property name="IconPixmap" type="a(iiay)" access="read"/><property name="ToolTip" type="(sa(iiay)ss)" access="read"/>
  <property name="ItemIsMenu" type="b" access="read"/><property name="Menu" type="o" access="read"/>
 </interface>
 <interface name="com.canonical.dbusmenu">
  <method name="GetLayout"><arg type="i" direction="in"/><arg type="i" direction="in"/><arg type="as" direction="in"/>
   <arg type="u" direction="out"/><arg type="(ia{sv}av)" direction="out"/></method>
  <method name="GetGroupProperties"><arg type="ai" direction="in"/><arg type="as" direction="in"/><arg type="a(ia{sv})" direction="out"/></method>
  <method name="GetProperty"><arg type="i" direction="in"/><arg type="s" direction="in"/><arg type="v" direction="out"/></method>
  <method name="Event"><arg type="i" direction="in"/><arg type="s" direction="in"/>
   <arg type="v" direction="in"/><arg type="u" direction="in"/></method>
  <method name="EventGroup"><arg type="a(isvu)" direction="in"/><arg type="ai" direction="out"/></method>
  <method name="AboutToShow"><arg type="i" direction="in"/><arg type="b" direction="out"/></method>
  <method name="AboutToShowGroup"><arg type="ai" direction="in"/><arg type="ai" direction="out"/><arg type="ai" direction="out"/></method>
  <signal name="LayoutUpdated"><arg type="u"/><arg type="i"/></signal>
  <property name="Version" type="u" access="read"/><property name="TextDirection" type="s" access="read"/>
  <property name="Status" type="s" access="read"/><property name="IconThemePath" type="as" access="read"/>
 </interface>
 <interface name="org.freedesktop.DBus.Properties">
  <method name="Get"><arg type="s" direction="in"/><arg type="s" direction="in"/><arg type="v" direction="out"/></method>
  <method name="GetAll"><arg type="s" direction="in"/><arg type="a{sv}" direction="out"/></method>
 </interface>
</node>
)SETOUCHBAR";

enum class eSEMenuKind
{
	Normal,
	Check,
	Radio,
	Separator,
	Submenu
};

struct SEMenuItem
{
	std::string m_Label;
	eSEMenuKind m_Kind = eSEMenuKind::Normal;
	bool m_bOn = false, m_bEnabled = true;
	eSETrayCommand m_Command = eSETrayCommand::Quit;
	std::string m_ModeId;
	std::vector<int> m_Children; // ids, which are places in the list
};

// Values put into a message, one after another.
class SEWriter
{
public:
	explicit SEWriter( DBusMessageIter* _pIter ) : m_pIter( _pIter ) {}

	void String( const char* _szValue ) { dbus_message_iter_append_basic( m_pIter, DBUS_TYPE_STRING, &_szValue ); }

	void Path( const char* _szValue ) { dbus_message_iter_append_basic( m_pIter, DBUS_TYPE_OBJECT_PATH, &_szValue ); }

	void Int( dbus_int32_t _iValue ) { dbus_message_iter_append_basic( m_pIter, DBUS_TYPE_INT32, &_iValue ); }

	void Unsigned( dbus_uint32_t _uiValue ) { dbus_message_iter_append_basic( m_pIter, DBUS_TYPE_UINT32, &_uiValue ); }

	void Bytes( const unsigned char* _pData, int _iCount ) { dbus_message_iter_append_fixed_array( m_pIter, DBUS_TYPE_BYTE, &_pData, _iCount ); }

	void Bool( bool _bValue )
	{
		const dbus_bool_t value = _bValue ? TRUE : FALSE;
		dbus_message_iter_append_basic( m_pIter, DBUS_TYPE_BOOLEAN, &value );
	}

	/// Calls _fnInside with a writer for what goes in a container.
	template <class Inside>
	void Open( int _iType, const char* _szSignature, Inside _fnInside )
	{
		DBusMessageIter inner;
		dbus_message_iter_open_container( m_pIter, _iType, _szSignature, &inner );
		SEWriter writer( &inner );
		_fnInside( writer );
		dbus_message_iter_close_container( m_pIter, &inner );
	}

	/// One entry of an a{sv}.
	template <class Value>
	void Entry( const char* _szKey, const char* _szSignature, Value _fnValue )
	{
		Open( DBUS_TYPE_DICT_ENTRY, nullptr,
		      [&]( SEWriter& _Entry )
		      {
			      _Entry.String( _szKey );
			      _Entry.Open( DBUS_TYPE_VARIANT, _szSignature, _fnValue );
		      } );
	}

private:
	DBusMessageIter* m_pIter;
};

} // namespace

struct SETrayIcon::SEImpl
{
	explicit SEImpl( const SETrayIconDescriptor* _pDescriptor ) : m_pDescriptor( _pDescriptor ) {}

	~SEImpl() { Disconnect(); }

	bool Connect();
	void Disconnect();
	void Register() const; // with the watcher, which shows the icon
	void Update();         // after a change
	void BuildMenu();
	void Signal( const char* _szPath, const char* _szInterface, const char* _szName ) const;

	static DBusHandlerResult OnMessage( DBusConnection* _pBus, DBusMessage* _pMessage, void* _pImpl );
	static DBusHandlerResult OnFilter( DBusConnection* _pBus, DBusMessage* _pMessage, void* _pImpl );

	DBusMessage* ItemProperty( DBusMessage* _pCall, const char* _szName ) const;
	DBusMessage* MenuCall( DBusMessage* _pCall );
	void WriteItemProperty( SEWriter& _Writer, const char* _szName ) const;
	void WriteIcon( SEWriter& _Writer ) const;
	void WriteMenuItem( SEWriter& _Writer, int _iId, int _iDepth ) const;
	void WriteMenuProperties( SEWriter& _Writer, int _iId ) const;
	void Click( int _iId ) const;

	const SETrayIconDescriptor* m_pDescriptor;
	DBusConnection* m_pBus = nullptr;
	std::string m_Name; // ours on the bus
	std::vector<SEMenuItem> m_Menu;
	std::shared_ptr<const SEModeStyle> m_Style; // the look in the menu
	std::string m_ModeName;
	dbus_uint32_t m_uiRevision = 1;
};

bool SETrayIcon::SEImpl::Connect()
{
	DBusError error;
	dbus_error_init( &error );
	m_pBus = dbus_bus_get_private( DBUS_BUS_SESSION, &error );
	dbus_error_free( &error );
	if ( !m_pBus )
	{
		return false;
	}
	dbus_connection_set_exit_on_disconnect( m_pBus, FALSE );
	m_Name = "org.kde.StatusNotifierItem-" + std::to_string( getpid() ) + "-1";
	dbus_bus_request_name( m_pBus, m_Name.c_str(), DBUS_NAME_FLAG_DO_NOT_QUEUE, nullptr );
	const DBusObjectPathVTable table{ nullptr, OnMessage, nullptr, nullptr, nullptr, nullptr };
	dbus_connection_register_object_path( m_pBus, SETOUCHBAR_ITEM_PATH, &table, this );
	dbus_connection_register_object_path( m_pBus, SETOUCHBAR_MENU_PATH, &table, this );
	// To show the icon again when the top bar restarts.
	dbus_connection_add_filter( m_pBus, OnFilter, this, nullptr );
	dbus_bus_add_match( m_pBus, "type='signal',interface='org.freedesktop.DBus',member='NameOwnerChanged',arg0='org.kde.StatusNotifierWatcher'",
	                    nullptr );
	BuildMenu();
	Register();
	return true;
}

void SETrayIcon::SEImpl::Disconnect()
{
	if ( m_pBus )
	{
		dbus_connection_close( m_pBus );
		dbus_connection_unref( m_pBus );
		m_pBus = nullptr;
	}
}

void SETrayIcon::SEImpl::Register() const
{
	DBusMessage* call =
	    dbus_message_new_method_call( SETOUCHBAR_WATCHER, "/StatusNotifierWatcher", SETOUCHBAR_WATCHER, "RegisterStatusNotifierItem" );
	DBusMessageIter arguments;
	dbus_message_iter_init_append( call, &arguments );
	SEWriter( &arguments ).String( m_Name.c_str() );
	dbus_message_set_no_reply( call, TRUE ); // nobody may be watching yet; then the watcher's arrival tells us
	dbus_connection_send( m_pBus, call, nullptr );
	dbus_message_unref( call );
}

void SETrayIcon::SEImpl::Signal( const char* _szPath, const char* _szInterface, const char* _szName ) const
{
	DBusMessage* signal = dbus_message_new_signal( _szPath, _szInterface, _szName );
	if ( std::strcmp( _szName, "LayoutUpdated" ) == 0 )
	{
		DBusMessageIter arguments;
		dbus_message_iter_init_append( signal, &arguments );
		SEWriter writer( &arguments );
		writer.Unsigned( m_uiRevision );
		writer.Int( 0 );
	}
	dbus_connection_send( m_pBus, signal, nullptr );
	dbus_message_unref( signal );
}

void SETrayIcon::SEImpl::Update()
{
	const auto style = m_pDescriptor->m_pModes->Current();
	const bool newMode = style != m_Style;
	BuildMenu();
	++m_uiRevision;
	Signal( SETOUCHBAR_MENU_PATH, SETOUCHBAR_MENU, "LayoutUpdated" );
	if ( newMode )
	{
		Signal( SETOUCHBAR_ITEM_PATH, SETOUCHBAR_ITEM, "NewToolTip" );
	}
}

void SETrayIcon::SEImpl::BuildMenu()
{
	const SETrayState state = m_pDescriptor->m_fnState();
	const SEModeLibrary& modes = *m_pDescriptor->m_pModes;
	const SEBarSettings& settings = *m_pDescriptor->m_pSettings;
	m_Style = modes.Current();
	m_ModeName = m_Style ? m_Style->m_Name : "";

	m_Menu.assign( 1, SEMenuItem{} ); // the root, id 0
	const auto add = [this]( int _iParent, SEMenuItem _Item )
	{
		m_Menu.push_back( std::move( _Item ) );
		const int id = static_cast<int>( m_Menu.size() ) - 1;
		m_Menu[static_cast<std::size_t>( _iParent )].m_Children.push_back( id );
		return id;
	};
	const auto item = []( const char* _szLabel, eSETrayCommand _Command )
	{
		SEMenuItem made;
		made.m_Label = _szLabel;
		made.m_Command = _Command;
		return made;
	};
	const auto check = [&]( const char* _szLabel, eSETrayCommand _Command, bool _bOn )
	{
		SEMenuItem made = item( _szLabel, _Command );
		made.m_Kind = eSEMenuKind::Check;
		made.m_bOn = _bOn;
		return made;
	};
	SEMenuItem separator;
	separator.m_Kind = eSEMenuKind::Separator;

	SEMenuItem version = item( "SE TouchBar " SETOUCHBAR_VERSION, eSETrayCommand::Toggle );
	version.m_bEnabled = false; // only to read
	add( 0, version );
	add( 0, separator );
	add( 0, item( state.m_bRunning ? "Stop" : "Start", eSETrayCommand::Toggle ) );
	SEMenuItem looks = item( "Look", eSETrayCommand::ChooseMode );
	looks.m_Kind = eSEMenuKind::Submenu;
	const int looksId = add( 0, looks );
	const std::string current = modes.CurrentId();
	for ( const SEModeEntry& entry : modes.List() )
	{
		SEMenuItem mode = item( entry.m_Style ? entry.m_Style->m_Name.c_str() : entry.m_Id.c_str(), eSETrayCommand::ChooseMode );
		mode.m_Kind = eSEMenuKind::Radio;
		mode.m_bOn = entry.m_Id == current;
		mode.m_bEnabled = entry.m_Style != nullptr; // a file with a mistake in it
		mode.m_ModeId = entry.m_Id;
		add( looksId, mode );
	}
	add( 0, item( "Next look", eSETrayCommand::NextMode ) );
	SEMenuItem demo = item( state.m_bDemo ? "Stop demo" : "Play demo", eSETrayCommand::Demo );
	demo.m_bEnabled = state.m_bRunning;
	add( 0, demo );
	add( 0, separator );
	SEMenuItem border = check( "Border around the screen", eSETrayCommand::Border, settings.m_Border );
	border.m_bEnabled = state.m_bRunning;
	add( 0, border );
	add( 0, check( "Function keys first", eSETrayCommand::FunctionKeys, settings.m_FunctionKeysFirst ) );
	add( 0, check( "App controls", eSETrayCommand::AppControls, settings.m_AppControls ) );
	add( 0, item( "Edit apps...", eSETrayCommand::EditApps ) );
	add( 0, item( "Open modes folder", eSETrayCommand::OpenModes ) );
	add( 0, separator );
	add( 0, item( "Quit", eSETrayCommand::Quit ) );
}

DBusHandlerResult SETrayIcon::SEImpl::OnFilter( DBusConnection*, DBusMessage* _pMessage, void* _pImpl )
{
	if ( dbus_message_is_signal( _pMessage, "org.freedesktop.DBus", "NameOwnerChanged" ) )
	{
		const char *name = nullptr, *before = nullptr, *after = nullptr;
		if ( dbus_message_get_args( _pMessage, nullptr, DBUS_TYPE_STRING, &name, DBUS_TYPE_STRING, &before, DBUS_TYPE_STRING, &after,
		                            DBUS_TYPE_INVALID ) &&
		     std::strcmp( name, SETOUCHBAR_WATCHER ) == 0 && after && *after )
		{
			static_cast<SEImpl*>( _pImpl )->Register();
		}
	}
	return DBUS_HANDLER_RESULT_NOT_YET_HANDLED;
}

DBusHandlerResult SETrayIcon::SEImpl::OnMessage( DBusConnection* _pBus, DBusMessage* _pMessage, void* _pImpl )
{
	auto* impl = static_cast<SEImpl*>( _pImpl );
	if ( dbus_message_get_type( _pMessage ) != DBUS_MESSAGE_TYPE_METHOD_CALL )
	{
		return DBUS_HANDLER_RESULT_NOT_YET_HANDLED;
	}
	const char* interface = dbus_message_get_interface( _pMessage );
	const char* member = dbus_message_get_member( _pMessage );
	const bool isMenu = std::strcmp( dbus_message_get_path( _pMessage ), SETOUCHBAR_MENU_PATH ) == 0;
	DBusMessage* reply = nullptr;
	if ( dbus_message_is_method_call( _pMessage, "org.freedesktop.DBus.Introspectable", "Introspect" ) )
	{
		reply = dbus_message_new_method_return( _pMessage );
		DBusMessageIter arguments;
		dbus_message_iter_init_append( reply, &arguments );
		SEWriter( &arguments ).String( SETOUCHBAR_INTROSPECTION );
	}
	else if ( interface && std::strcmp( interface, SETOUCHBAR_PROPERTIES ) == 0 )
	{
		const char *ofInterface = nullptr, *name = nullptr;
		const bool all = std::strcmp( member, "GetAll" ) == 0;
		if ( all ? dbus_message_get_args( _pMessage, nullptr, DBUS_TYPE_STRING, &ofInterface, DBUS_TYPE_INVALID )
		         : dbus_message_get_args( _pMessage, nullptr, DBUS_TYPE_STRING, &ofInterface, DBUS_TYPE_STRING, &name, DBUS_TYPE_INVALID ) )
		{
			reply = impl->ItemProperty( _pMessage, all ? nullptr : name );
		}
	}
	else if ( isMenu )
	{
		reply = impl->MenuCall( _pMessage );
	}
	else if ( member && ( std::strcmp( member, "Activate" ) == 0 || std::strcmp( member, "SecondaryActivate" ) == 0 ||
	                      std::strcmp( member, "ContextMenu" ) == 0 || std::strcmp( member, "Scroll" ) == 0 ) )
	{
		reply = dbus_message_new_method_return( _pMessage ); // the menu is all there is
	}
	if ( !reply )
	{
		reply = dbus_message_new_error( _pMessage, DBUS_ERROR_UNKNOWN_METHOD, "SE TouchBar does not know that" );
	}
	dbus_connection_send( _pBus, reply, nullptr );
	dbus_message_unref( reply );
	return DBUS_HANDLER_RESULT_HANDLED;
}

// Get or, with no name, GetAll, for the item or the menu.
DBusMessage* SETrayIcon::SEImpl::ItemProperty( DBusMessage* _pCall, const char* _szName ) const
{
	const bool isMenu = std::strcmp( dbus_message_get_path( _pCall ), SETOUCHBAR_MENU_PATH ) == 0;
	static const char* const itemNames[] = { "Category", "Id",         "Title",   "Status",     "WindowId",
		                                     "IconName", "IconPixmap", "ToolTip", "ItemIsMenu", "Menu" };
	static const char* const menuNames[] = { "Version", "TextDirection", "Status", "IconThemePath" };
	DBusMessage* reply = dbus_message_new_method_return( _pCall );
	DBusMessageIter arguments;
	dbus_message_iter_init_append( reply, &arguments );
	SEWriter writer( &arguments );
	const auto write = [&]( SEWriter& _Writer, const char* _szProperty )
	{
		if ( isMenu )
		{
			if ( std::strcmp( _szProperty, "Version" ) == 0 )
			{
				_Writer.Unsigned( 3 );
			}
			else if ( std::strcmp( _szProperty, "IconThemePath" ) == 0 )
			{
				_Writer.Open( DBUS_TYPE_ARRAY, "s", []( SEWriter& ) {} );
			}
			else
			{
				_Writer.String( std::strcmp( _szProperty, "TextDirection" ) == 0 ? "ltr" : "normal" );
			}
			return;
		}
		WriteItemProperty( _Writer, _szProperty );
	};
	const auto signatureOf = [&]( const char* _szProperty ) -> const char*
	{
		if ( isMenu )
		{
			return std::strcmp( _szProperty, "Version" ) == 0 ? "u" : std::strcmp( _szProperty, "IconThemePath" ) == 0 ? "as" : "s";
		}
		const std::string name = _szProperty;
		return name == "WindowId"     ? "i"
		       : name == "IconPixmap" ? "a(iiay)"
		       : name == "ToolTip"    ? "(sa(iiay)ss)"
		       : name == "ItemIsMenu" ? "b"
		       : name == "Menu"       ? "o"
		                              : "s";
	};
	if ( !_szName )
	{
		writer.Open( DBUS_TYPE_ARRAY, "{sv}",
		             [&]( SEWriter& _Dictionary )
		             {
			             const auto all = [&]( const char* const* _pNames, std::size_t _uiCount )
			             {
				             for ( std::size_t i = 0; i < _uiCount; ++i )
				             {
					             _Dictionary.Entry( _pNames[i], signatureOf( _pNames[i] ), [&]( SEWriter& _Value ) { write( _Value, _pNames[i] ); } );
				             }
			             };
			             if ( isMenu )
			             {
				             all( menuNames, std::size( menuNames ) );
			             }
			             else
			             {
				             all( itemNames, std::size( itemNames ) );
			             }
		             } );
		return reply;
	}
	const char* const* names = isMenu ? menuNames : itemNames;
	const std::size_t count = isMenu ? std::size( menuNames ) : std::size( itemNames );
	for ( std::size_t i = 0; i < count; ++i )
	{
		if ( std::strcmp( names[i], _szName ) == 0 )
		{
			writer.Open( DBUS_TYPE_VARIANT, signatureOf( _szName ), [&]( SEWriter& _Value ) { write( _Value, _szName ); } );
			return reply;
		}
	}
	dbus_message_unref( reply );
	return dbus_message_new_error( _pCall, DBUS_ERROR_UNKNOWN_PROPERTY, "no such property" );
}

void SETrayIcon::SEImpl::WriteItemProperty( SEWriter& _Writer, const char* _szName ) const
{
	const std::string name = _szName;
	if ( name == "Category" )
	{
		_Writer.String( "ApplicationStatus" );
	}
	else if ( name == "Id" )
	{
		_Writer.String( "setouchbar" );
	}
	else if ( name == "Title" )
	{
		_Writer.String( "SE TouchBar" );
	}
	else if ( name == "Status" )
	{
		_Writer.String( "Active" );
	}
	else if ( name == "WindowId" )
	{
		_Writer.Int( 0 );
	}
	else if ( name == "IconName" )
	{
		_Writer.String( "" ); // the picture is in IconPixmap
	}
	else if ( name == "IconPixmap" )
	{
		WriteIcon( _Writer );
	}
	else if ( name == "ToolTip" )
	{
		_Writer.Open( DBUS_TYPE_STRUCT, nullptr,
		              [&]( SEWriter& _Tip )
		              {
			              _Tip.String( "" );
			              _Tip.Open( DBUS_TYPE_ARRAY, "(iiay)", []( SEWriter& ) {} );
			              _Tip.String( "SE TouchBar " SETOUCHBAR_VERSION );
			              _Tip.String( m_ModeName.c_str() );
		              } );
	}
	else if ( name == "ItemIsMenu" )
	{
		_Writer.Bool( true );
	}
	else if ( name == "Menu" )
	{
		_Writer.Path( SETOUCHBAR_MENU_PATH );
	}
}

// The app's icon, the same for every look. The .ico file has it in several sizes,
// each as a header of 40 bytes and then rows of blue, green, red, alpha from the bottom up.
void SETrayIcon::SEImpl::WriteIcon( SEWriter& _Writer ) const
{
	const auto number = []( std::size_t _At, int _iBytes )
	{
		std::size_t value = 0;
		for ( int i = _iBytes - 1; i >= 0; --i )
		{
			value = value << 8 | SETOUCHBAR_ICON_FILE[_At + static_cast<std::size_t>( i )];
		}
		return value;
	};
	_Writer.Open( DBUS_TYPE_ARRAY, "(iiay)",
	              [&]( SEWriter& _Pictures )
	              {
		              for ( std::size_t i = 0; i < number( 4, 2 ); ++i )
		              {
			              const std::size_t entry = 6 + i * 16, size = number( entry, 1 ), pixels = number( entry + 12, 4 ) + 40;
			              if ( size == 0 ) // 256, which is a PNG
			              {
				              continue;
			              }
			              std::vector<unsigned char> bytes;
			              bytes.reserve( size * size * 4 );
			              for ( std::size_t y = 0; y < size; ++y )
			              {
				              for ( std::size_t x = 0; x < size; ++x )
				              {
					              const std::size_t from = pixels + ( ( size - 1 - y ) * size + x ) * 4;
					              for ( std::size_t channel = 4; channel-- > 0; )
					              {
						              bytes.push_back( SETOUCHBAR_ICON_FILE[from + channel] ); // ARGB, most significant first
					              }
				              }
			              }
			              _Pictures.Open( DBUS_TYPE_STRUCT, nullptr,
			                              [&]( SEWriter& _Picture )
			                              {
				                              _Picture.Int( static_cast<int>( size ) );
				                              _Picture.Int( static_cast<int>( size ) );
				                              _Picture.Open( DBUS_TYPE_ARRAY, "y", [&]( SEWriter& _Bytes )
				                                             { _Bytes.Bytes( bytes.data(), static_cast<int>( bytes.size() ) ); } );
			                              } );
		              }
	              } );
}

void SETrayIcon::SEImpl::WriteMenuProperties( SEWriter& _Writer, int _iId ) const
{
	const SEMenuItem& item = m_Menu[static_cast<std::size_t>( _iId )];
	_Writer.Open( DBUS_TYPE_ARRAY, "{sv}",
	              [&]( SEWriter& _Properties )
	              {
		              if ( _iId == 0 )
		              {
			              _Properties.Entry( "children-display", "s", []( SEWriter& _Value ) { _Value.String( "submenu" ); } );
			              return;
		              }
		              if ( item.m_Kind == eSEMenuKind::Separator )
		              {
			              _Properties.Entry( "type", "s", []( SEWriter& _Value ) { _Value.String( "separator" ); } );
			              return;
		              }
		              _Properties.Entry( "label", "s", [&]( SEWriter& _Value ) { _Value.String( item.m_Label.c_str() ); } );
		              _Properties.Entry( "enabled", "b", [&]( SEWriter& _Value ) { _Value.Bool( item.m_bEnabled ); } );
		              if ( item.m_Kind == eSEMenuKind::Check || item.m_Kind == eSEMenuKind::Radio )
		              {
			              const char* type = item.m_Kind == eSEMenuKind::Check ? "checkmark" : "radio";
			              _Properties.Entry( "toggle-type", "s", [&]( SEWriter& _Value ) { _Value.String( type ); } );
			              _Properties.Entry( "toggle-state", "i", [&]( SEWriter& _Value ) { _Value.Int( item.m_bOn ? 1 : 0 ); } );
		              }
		              if ( item.m_Kind == eSEMenuKind::Submenu )
		              {
			              _Properties.Entry( "children-display", "s", []( SEWriter& _Value ) { _Value.String( "submenu" ); } );
		              }
	              } );
}

void SETrayIcon::SEImpl::WriteMenuItem( SEWriter& _Writer, int _iId, int _iDepth ) const
{
	_Writer.Open( DBUS_TYPE_STRUCT, nullptr,
	              [&]( SEWriter& _Item )
	              {
		              _Item.Int( _iId );
		              WriteMenuProperties( _Item, _iId );
		              _Item.Open( DBUS_TYPE_ARRAY, "v",
		                          [&]( SEWriter& _Children )
		                          {
			                          if ( _iDepth == 0 )
			                          {
				                          return;
			                          }
			                          for ( int child : m_Menu[static_cast<std::size_t>( _iId )].m_Children )
			                          {
				                          _Children.Open( DBUS_TYPE_VARIANT, "(ia{sv}av)",
				                                          [&]( SEWriter& _Value ) { WriteMenuItem( _Value, child, _iDepth - 1 ); } );
			                          }
		                          } );
	              } );
}

DBusMessage* SETrayIcon::SEImpl::MenuCall( DBusMessage* _pCall )
{
	const auto known = [this]( dbus_int32_t _iId )
	{
		return _iId >= 0 && _iId < static_cast<dbus_int32_t>( m_Menu.size() );
	};
	DBusMessage* reply = nullptr;
	DBusMessageIter arguments, in;
	if ( dbus_message_is_method_call( _pCall, SETOUCHBAR_MENU, "GetLayout" ) )
	{
		dbus_int32_t parent = 0, depth = -1;
		dbus_message_get_args( _pCall, nullptr, DBUS_TYPE_INT32, &parent, DBUS_TYPE_INT32, &depth, DBUS_TYPE_INVALID );
		if ( !known( parent ) )
		{
			return dbus_message_new_error( _pCall, DBUS_ERROR_INVALID_ARGS, "no such item" );
		}
		reply = dbus_message_new_method_return( _pCall );
		dbus_message_iter_init_append( reply, &arguments );
		SEWriter writer( &arguments );
		writer.Unsigned( m_uiRevision );
		WriteMenuItem( writer, parent, depth < 0 ? 1 << 20 : depth );
	}
	else if ( dbus_message_is_method_call( _pCall, SETOUCHBAR_MENU, "GetGroupProperties" ) )
	{
		std::vector<dbus_int32_t> ids;
		if ( dbus_message_iter_init( _pCall, &in ) && dbus_message_iter_get_arg_type( &in ) == DBUS_TYPE_ARRAY )
		{
			DBusMessageIter list;
			for ( dbus_message_iter_recurse( &in, &list ); dbus_message_iter_get_arg_type( &list ) == DBUS_TYPE_INT32;
			      dbus_message_iter_next( &list ) )
			{
				dbus_int32_t id = 0;
				dbus_message_iter_get_basic( &list, &id );
				ids.push_back( id );
			}
		}
		if ( ids.empty() )
		{
			for ( std::size_t i = 0; i < m_Menu.size(); ++i )
			{
				ids.push_back( static_cast<dbus_int32_t>( i ) );
			}
		}
		reply = dbus_message_new_method_return( _pCall );
		dbus_message_iter_init_append( reply, &arguments );
		SEWriter( &arguments )
		    .Open( DBUS_TYPE_ARRAY, "(ia{sv})",
		           [&]( SEWriter& _List )
		           {
			           for ( dbus_int32_t id : ids )
			           {
				           if ( known( id ) )
				           {
					           _List.Open( DBUS_TYPE_STRUCT, nullptr,
					                       [&]( SEWriter& _Item )
					                       {
						                       _Item.Int( id );
						                       WriteMenuProperties( _Item, id );
					                       } );
				           }
			           }
		           } );
	}
	else if ( dbus_message_is_method_call( _pCall, SETOUCHBAR_MENU, "Event" ) )
	{
		dbus_int32_t id = 0;
		const char* event = nullptr;
		if ( dbus_message_iter_init( _pCall, &in ) && dbus_message_iter_get_arg_type( &in ) == DBUS_TYPE_INT32 )
		{
			dbus_message_iter_get_basic( &in, &id );
			if ( dbus_message_iter_next( &in ) && dbus_message_iter_get_arg_type( &in ) == DBUS_TYPE_STRING )
			{
				dbus_message_iter_get_basic( &in, &event );
			}
		}
		if ( event && std::strcmp( event, "clicked" ) == 0 && known( id ) )
		{
			Click( id );
		}
		reply = dbus_message_new_method_return( _pCall );
	}
	else if ( dbus_message_is_method_call( _pCall, SETOUCHBAR_MENU, "EventGroup" ) )
	{
		if ( dbus_message_iter_init( _pCall, &in ) && dbus_message_iter_get_arg_type( &in ) == DBUS_TYPE_ARRAY )
		{
			DBusMessageIter list;
			for ( dbus_message_iter_recurse( &in, &list ); dbus_message_iter_get_arg_type( &list ) == DBUS_TYPE_STRUCT;
			      dbus_message_iter_next( &list ) )
			{
				DBusMessageIter fields;
				dbus_message_iter_recurse( &list, &fields );
				dbus_int32_t id = 0;
				const char* event = nullptr;
				dbus_message_iter_get_basic( &fields, &id );
				dbus_message_iter_next( &fields );
				dbus_message_iter_get_basic( &fields, &event );
				if ( event && std::strcmp( event, "clicked" ) == 0 && known( id ) )
				{
					Click( id );
				}
			}
		}
		reply = dbus_message_new_method_return( _pCall );
		dbus_message_iter_init_append( reply, &arguments );
		SEWriter( &arguments ).Open( DBUS_TYPE_ARRAY, "i", []( SEWriter& ) {} );
	}
	else if ( dbus_message_is_method_call( _pCall, SETOUCHBAR_MENU, "AboutToShow" ) )
	{
		reply = dbus_message_new_method_return( _pCall );
		dbus_message_iter_init_append( reply, &arguments );
		SEWriter( &arguments ).Bool( false ); // the menu is always up to date
	}
	else if ( dbus_message_is_method_call( _pCall, SETOUCHBAR_MENU, "AboutToShowGroup" ) )
	{
		reply = dbus_message_new_method_return( _pCall );
		dbus_message_iter_init_append( reply, &arguments );
		SEWriter writer( &arguments );
		writer.Open( DBUS_TYPE_ARRAY, "i", []( SEWriter& ) {} );
		writer.Open( DBUS_TYPE_ARRAY, "i", []( SEWriter& ) {} );
	}
	return reply;
}

void SETrayIcon::SEImpl::Click( int _iId ) const
{
	const SEMenuItem& item = m_Menu[static_cast<std::size_t>( _iId )];
	if ( item.m_Kind == eSEMenuKind::Separator || item.m_Kind == eSEMenuKind::Submenu || !item.m_bEnabled || _iId == 0 )
	{
		return;
	}
	m_pDescriptor->m_fnCommand( item.m_Command, item.m_ModeId );
}

SETrayIcon::SETrayIcon( const SETrayIconDescriptor* _pDescriptor )
    : m_Descriptor( *_pDescriptor ), m_pImpl( std::make_unique<SEImpl>( &m_Descriptor ) )
{
	m_Thread = std::thread( [this] { Run(); } );
}

SETrayIcon::~SETrayIcon()
{
	m_bStopping = true;
	m_Thread.join();
}

void SETrayIcon::Run()
{
	SEImpl& impl = *m_pImpl;
	while ( !m_bStopping )
	{
		if ( !impl.m_pBus && !impl.Connect() )
		{
			std::this_thread::sleep_for( std::chrono::seconds( 2 ) ); // the session bus is not up yet
			continue;
		}
		if ( m_bChanged.exchange( false ) )
		{
			impl.Update();
		}
		if ( !dbus_connection_read_write_dispatch( impl.m_pBus, 100 ) )
		{
			impl.Disconnect(); // the bus went away: try again
		}
	}
	impl.Disconnect();
}
