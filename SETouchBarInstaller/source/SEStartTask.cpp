// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <string>

#include <windows.h>
#include <comdef.h>
#include <taskschd.h>

#include <SEStartTask.h>

namespace
{

_COM_SMARTPTR_TYPEDEF( ITaskService, __uuidof( ITaskService ) );
_COM_SMARTPTR_TYPEDEF( ITaskFolder, __uuidof( ITaskFolder ) );
_COM_SMARTPTR_TYPEDEF( IRegisteredTask, __uuidof( IRegisteredTask ) );

const wchar_t SETOUCHBAR_TASK[] = L"SE TouchBar"; // the app looks for this name

// Full control for administrators and the system; signed-in people may read and run.
const wchar_t SETOUCHBAR_TASK_ACCESS[] = L"D:P(A;;FA;;;BA)(A;;FA;;;SY)(A;;GRGX;;;IU)";

const wchar_t SETOUCHBAR_TASK_START[] =
    L"<?xml version=\"1.0\" encoding=\"UTF-16\"?>"
    L"<Task version=\"1.2\" xmlns=\"http://schemas.microsoft.com/windows/2004/02/mit/task\">"
    L"<RegistrationInfo><Author>SE TouchBar</Author>"
    L"<Description>Turns on the Touch Bar when SE TouchBar starts.</Description></RegistrationInfo>"
    L"<Principals><Principal id=\"System\"><UserId>S-1-5-18</UserId><RunLevel>HighestAvailable</RunLevel></Principal></Principals>"
    L"<Settings><MultipleInstancesPolicy>IgnoreNew</MultipleInstancesPolicy>"
    L"<DisallowStartIfOnBatteries>false</DisallowStartIfOnBatteries><StopIfGoingOnBatteries>false</StopIfGoingOnBatteries>"
    L"<ExecutionTimeLimit>PT5M</ExecutionTimeLimit><Priority>4</Priority></Settings>"
    L"<Actions Context=\"System\"><Exec><Command>\"";
const wchar_t SETOUCHBAR_TASK_END[] = L"\"</Command><Arguments>start</Arguments></Exec></Actions></Task>";

ITaskFolderPtr TaskFolder()
{
	ITaskServicePtr service;
	ITaskFolderPtr folder;
	if ( SUCCEEDED( service.CreateInstance( __uuidof( TaskScheduler ) ) ) &&
	     SUCCEEDED( service->Connect( _variant_t(), _variant_t(), _variant_t(), _variant_t() ) ) )
	{
		service->GetFolder( _bstr_t( L"\\" ), &folder );
	}
	return folder;
}

} // namespace

bool SEStartTask::Register( const std::wstring& _Program )
{
	const ITaskFolderPtr folder = TaskFolder();
	if ( !folder )
	{
		return false;
	}
	const std::wstring xml = SETOUCHBAR_TASK_START + _Program + SETOUCHBAR_TASK_END;
	IRegisteredTaskPtr task;
	return SUCCEEDED( folder->RegisterTask( _bstr_t( SETOUCHBAR_TASK ), _bstr_t( xml.c_str() ), TASK_CREATE_OR_UPDATE, _variant_t(), _variant_t(),
	                                        TASK_LOGON_SERVICE_ACCOUNT, _variant_t( SETOUCHBAR_TASK_ACCESS ), &task ) );
}

bool SEStartTask::Unregister()
{
	const ITaskFolderPtr folder = TaskFolder();
	if ( !folder )
	{
		return false;
	}
	const HRESULT result = folder->DeleteTask( _bstr_t( SETOUCHBAR_TASK ), 0 );
	return SUCCEEDED( result ) || result == HRESULT_FROM_WIN32( ERROR_FILE_NOT_FOUND );
}
