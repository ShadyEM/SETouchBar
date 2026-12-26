# For nmake, which comes with Visual Studio. In an "x64 Native Tools Command
# Prompt" (or the x86 one for 32-bit programs), in this folder:
#
#   nmake            everything, into bin\nmake
#   nmake library    only the library, touchbar.lib
#   nmake app        only the app and its setup program
#   nmake installer  the installer, with the app inside
#   nmake clean      removes what was built

OUT = bin\nmake
OBJ = $(OUT)\obj

!if [for %d in (library setup examples app signin installer) do @if not exist $(OBJ)\%d mkdir $(OBJ)\%d]
!endif

CXX_FLAGS = /nologo /c /std:c++17 /O2 /W4 /permissive- /EHsc /MT /MP \
	/DNDEBUG /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN
LIBRARY_LIBS = winusb.lib setupapi.lib hid.lib user32.lib gdi32.lib advapi32.lib winmm.lib
SETUP_LIBS = setupapi.lib newdev.lib cfgmgr32.lib user32.lib advapi32.lib
APP_LIBS = $(LIBRARY_LIBS) shell32.lib comctl32.lib comdlg32.lib ole32.lib oleaut32.lib 	taskschd.lib wtsapi32.lib powrprof.lib dxva2.lib windowscodecs.lib windowsapp.lib
SIGN_IN_LIBS = $(LIBRARY_LIBS) wtsapi32.lib shell32.lib
INSTALLER_LIBS = user32.lib shell32.lib advapi32.lib comctl32.lib ole32.lib oleaut32.lib taskschd.lib

LIBRARY_OBJECTS = \
	$(OBJ)\library\SETouchBar.obj \
	$(OBJ)\library\SETouchInput.obj

SETUP_OBJECTS = \
	$(OBJ)\setup\SESetupDevice.obj \
	$(OBJ)\setup\SETouchBarSetup.obj \
	$(OBJ)\setup\TouchBarSetup.obj

APP_OBJECTS = \
	$(OBJ)\app\SEAppProcess.obj \
	$(OBJ)\app\SEMainWindow.obj \
	$(OBJ)\app\SEModeEditor.obj \
	$(OBJ)\app\SEModeEditorDocument.obj \
	$(OBJ)\app\SEModeEditorIcon.obj \
	$(OBJ)\app\SEModeEditorLayers.obj \
	$(OBJ)\app\SEModeEditorTools.obj \
	$(OBJ)\app\SETouchBarApp.obj \
	$(OBJ)\app\SEWindowsHelpers.obj \
	$(OBJ)\app\SEWindowsLook.obj \
	$(OBJ)\app\SEWindowsLookFiles.obj \
	$(OBJ)\app\SEAppProfiles.obj \
	$(OBJ)\app\SEBarController.obj \
	$(OBJ)\app\SEBarKeys.obj \
	$(OBJ)\app\SEBarScreen.obj \
	$(OBJ)\app\SEBarSession.obj \
	$(OBJ)\app\SEComputer.obj \
	$(OBJ)\app\SEScreenBorder.obj \
	$(OBJ)\app\SEScreenStrip.obj \
	$(OBJ)\app\SETouchBarSurface.obj \
	$(OBJ)\app\SEComputerLayers.obj \
	$(OBJ)\app\SEGameLayers.obj \
	$(OBJ)\app\SEKeyLayers.obj \
	$(OBJ)\app\SELayerTools.obj \
	$(OBJ)\app\SELayerTypes.obj \
	$(OBJ)\app\SESceneryLayers.obj \
	$(OBJ)\app\SEShapeLayers.obj \
	$(OBJ)\app\SEJson.obj \
	$(OBJ)\app\SEModeLibrary.obj \
	$(OBJ)\app\SEModeStyle.obj \
	$(OBJ)\app\SEBuiltInModes.obj \
	$(OBJ)\app\SEMusicAnalyzer.obj \
	$(OBJ)\app\SENowPlaying.obj \
	$(OBJ)\app\SESoundCapture.obj \
	$(OBJ)\app\SEText.obj \
	$(OBJ)\app\SEFont.obj \
	$(OBJ)\app\SEUnicode.obj

SIGN_IN_OBJECTS = \
	$(OBJ)\signin\SESignInKeys.obj \
	$(OBJ)\signin\SESignInScreen.obj \
	$(OBJ)\signin\SESignInService.obj \
	$(OBJ)\signin\TouchBarSignIn.obj

INSTALLER_OBJECTS = \
	$(OBJ)\installer\SEInstallation.obj \
	$(OBJ)\installer\SEInstallerDialogs.obj \
	$(OBJ)\installer\SEStartTask.obj \
	$(OBJ)\installer\SETouchBarInstaller.obj

LIBRARY_HEADERS = \
	TouchBar\header\TouchBar\*.h \
	TouchBar\source\TouchBar\*.h

APP_HEADERS = \
	SETouchBar\data\SEVersion.h \
	SETouchBar\header\App\Windows\*.h \
	SETouchBar\header\Apps\*.h \
	SETouchBar\header\Bar\*.h \
	SETouchBar\header\Bar\Windows\*.h \
	SETouchBar\header\Drawing\*.h \
	SETouchBar\header\Layers\*.h \
	SETouchBar\header\Modes\*.h \
	SETouchBar\header\Music\*.h \
	SETouchBar\header\Text\*.h \
	SETouchBar\header\Text\Windows\*.h

all: library examples app installer

library: $(OUT)\touchbar.lib

examples: $(OUT)\touchbar-clear.exe $(OUT)\touchbar-marquee.exe $(OUT)\touchbar-buttons.exe

app: $(OUT)\SETouchBar.exe $(OUT)\touchbar-setup.exe $(OUT)\apps.ini

installer: $(OUT)\SETouchBarInstaller.exe

clean:
	-if exist $(OUT) rmdir /s /q $(OUT)

.SUFFIXES: .cpp

{TouchBar\source\TouchBar}.cpp{$(OBJ)\library}.obj::
	$(CXX) $(CXX_FLAGS) /ITouchBar\header /ITouchBar\source /Fo$(OBJ)\library\ $<

{TouchBarSetup\source}.cpp{$(OBJ)\setup}.obj::
	$(CXX) $(CXX_FLAGS) /ITouchBarSetup\header /ITouchBar\header /Fo$(OBJ)\setup\ $<

{TouchBarExamples\source}.cpp{$(OBJ)\examples}.obj::
	$(CXX) $(CXX_FLAGS) /ITouchBarExamples\header /ITouchBar\header /Fo$(OBJ)\examples\ $<

{SETouchBar\source\App\Windows}.cpp{$(OBJ)\app}.obj::
	$(CXX) $(CXX_FLAGS) /ISETouchBar\header /ISETouchBar\data /ITouchBar\header /Fo$(OBJ)\app\ $<

{SETouchBar\source\Apps}.cpp{$(OBJ)\app}.obj::
	$(CXX) $(CXX_FLAGS) /ISETouchBar\header /ISETouchBar\data /ITouchBar\header /Fo$(OBJ)\app\ $<

{SETouchBar\source\Bar}.cpp{$(OBJ)\app}.obj::
	$(CXX) $(CXX_FLAGS) /ISETouchBar\header /ISETouchBar\data /ITouchBar\header /Fo$(OBJ)\app\ $<

{SETouchBar\source\Bar\Windows}.cpp{$(OBJ)\app}.obj::
	$(CXX) $(CXX_FLAGS) /ISETouchBar\header /ISETouchBar\data /ITouchBar\header /Fo$(OBJ)\app\ $<

{SETouchBar\source\Layers}.cpp{$(OBJ)\app}.obj::
	$(CXX) $(CXX_FLAGS) /ISETouchBar\header /ISETouchBar\data /ITouchBar\header /Fo$(OBJ)\app\ $<

{SETouchBar\source\Modes}.cpp{$(OBJ)\app}.obj::
	$(CXX) $(CXX_FLAGS) /ISETouchBar\header /ISETouchBar\data /ITouchBar\header /Fo$(OBJ)\app\ $<

{SETouchBar\source\Modes\Windows}.cpp{$(OBJ)\app}.obj::
	$(CXX) $(CXX_FLAGS) /ISETouchBar\header /ISETouchBar\data /ITouchBar\header /Fo$(OBJ)\app\ $<

{SETouchBar\source\Music}.cpp{$(OBJ)\app}.obj::
	$(CXX) $(CXX_FLAGS) /ISETouchBar\header /ISETouchBar\data /ITouchBar\header /Fo$(OBJ)\app\ $<

{SETouchBar\source\Music\Windows}.cpp{$(OBJ)\app}.obj::
	$(CXX) $(CXX_FLAGS) /ISETouchBar\header /ISETouchBar\data /ITouchBar\header /Fo$(OBJ)\app\ $<

{SETouchBar\source\Text}.cpp{$(OBJ)\app}.obj::
	$(CXX) $(CXX_FLAGS) /ISETouchBar\header /ISETouchBar\data /ITouchBar\header /Fo$(OBJ)\app\ $<

{SETouchBar\source\Text\Windows}.cpp{$(OBJ)\app}.obj::
	$(CXX) $(CXX_FLAGS) /ISETouchBar\header /ISETouchBar\data /ITouchBar\header /Fo$(OBJ)\app\ $<

{TouchBarSignIn\source}.cpp{$(OBJ)\signin}.obj::
	$(CXX) $(CXX_FLAGS) /ITouchBarSignIn\header /ITouchBar\header /ITouchBarExamples\header /Fo$(OBJ)\signin\ $<

{SETouchBarInstaller\source}.cpp{$(OBJ)\installer}.obj::
	$(CXX) $(CXX_FLAGS) /ISETouchBarInstaller\header /ISETouchBar\data /Fo$(OBJ)\installer\ $<

$(LIBRARY_OBJECTS): $(LIBRARY_HEADERS)

$(SETUP_OBJECTS): TouchBarSetup\header\*.h TouchBar\header\TouchBar\*.h

$(APP_OBJECTS): $(APP_HEADERS) TouchBar\header\TouchBar\*.h

$(OUT)\touchbar.lib: $(LIBRARY_OBJECTS)
	lib /nologo /out:$@ $(LIBRARY_OBJECTS)

$(OUT)\touchbar-setup.exe: $(SETUP_OBJECTS)
	link /nologo /out:$@ $(SETUP_OBJECTS) $(SETUP_LIBS)

$(OBJ)\examples\SEClearExample.obj: TouchBarExamples\header\*.h TouchBar\header\TouchBar\*.h

$(OUT)\touchbar-clear.exe: $(OBJ)\examples\SEClearExample.obj $(OUT)\touchbar.lib
	link /nologo /out:$@ $** $(LIBRARY_LIBS)

$(OBJ)\examples\SEMarqueeExample.obj: TouchBarExamples\header\*.h TouchBar\header\TouchBar\*.h

$(OUT)\touchbar-marquee.exe: $(OBJ)\examples\SEMarqueeExample.obj $(OUT)\touchbar.lib
	link /nologo /out:$@ $** $(LIBRARY_LIBS)

$(OBJ)\examples\SEButtonsExample.obj: TouchBarExamples\header\*.h TouchBar\header\TouchBar\*.h

$(OUT)\touchbar-buttons.exe: $(OBJ)\examples\SEButtonsExample.obj $(OUT)\touchbar.lib
	link /nologo /out:$@ $** $(LIBRARY_LIBS)

$(OBJ)\app\SETouchBar.res: SETouchBar\data\SETouchBar.rc SETouchBar\data\SEVersion.h SETouchBar\data\modes\*.json
	rc /nologo /iSETouchBar\data /fo$@ SETouchBar\data\SETouchBar.rc

$(OUT)\SETouchBar.exe: $(APP_OBJECTS) $(OBJ)\app\SETouchBar.res $(OUT)\touchbar.lib
	link /nologo /manifest:embed /subsystem:windows /out:$@ $** $(APP_LIBS)

# Only if missing: people edit their copy.
$(OUT)\apps.ini:
	copy SETouchBar\data\apps.ini $@

$(SIGN_IN_OBJECTS): TouchBarSignIn\header\*.h TouchBarExamples\header\*.h TouchBar\header\TouchBar\*.h

$(OUT)\touchbar-signin.exe: $(SIGN_IN_OBJECTS) $(OUT)\touchbar.lib
	link /nologo /subsystem:windows /out:$@ $** $(SIGN_IN_LIBS)

$(INSTALLER_OBJECTS): SETouchBarInstaller\header\*.h SETouchBar\data\SEVersion.h

$(OBJ)\installer\SETouchBarInstaller.res: SETouchBarInstaller\data\SETouchBarInstaller.rc SETouchBar\data\SEVersion.h \
		SETouchBar\data\apps.ini $(OUT)\SETouchBar.exe $(OUT)\touchbar-setup.exe $(OUT)\touchbar-signin.exe
	rc /nologo /iSETouchBar\data /i$(OUT) /fo$@ SETouchBarInstaller\data\SETouchBarInstaller.rc

$(OUT)\SETouchBarInstaller.exe: $(INSTALLER_OBJECTS) $(OBJ)\installer\SETouchBarInstaller.res
	link /nologo /manifest:embed /subsystem:windows /out:$@ $** $(INSTALLER_LIBS)
