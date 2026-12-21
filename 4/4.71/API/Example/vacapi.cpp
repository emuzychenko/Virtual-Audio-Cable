/*

This program demonstrates how to use Virtual Audio Cable control API.

Can be built using MS VC++ 2008 (compiler version 15.00) and higher.

Don't forget to replace GUIDs in params.h.

To build the executable, use the following command line:

cl vacapi.cpp

You can use DDK build utility or Visual Studio project instead.

*/





#include "prefix.h"



__pragma (warning (disable: 4514 4710))

#if _MSC_VER >= 1900

  __pragma (warning (disable: 5045))

#endif



__pragma (warning (push))
__pragma (warning (disable: 4201 4619 4668 4820))


#include <stdlib.h>
#include <stdio.h>

#include <windows.h>

__pragma (warning (disable: 4201))

#include <setupapi.h>
#include <winioctl.h>

__pragma (warning (pop))



#include "params.h"



__pragma (warning (push))
__pragma (warning (disable: 4619 4464 4820))

#include "..\vacapi.h"

__pragma (warning (pop))



#include "vacinterface.h"



using namespace VirtualAudioCable;

__pragma (warning (disable: 4482 4711))





/*
######################################################################

Compiler and linker directives
======================================================================

######################################################################
*/





#pragma comment (lib, "user32.lib")
#pragma comment (lib, "setupapi.lib")





/*
######################################################################

Constants
======================================================================

######################################################################
*/





struct __declspec (uuid (ProductGuidStr)) ProductGuid;


enum AppResultCodes {

  ARC_Success = 0,
  ARC_CommandLineError,
  ARC_DriverNotFound,
  ARC_ApiError,
  ARC_NotSupported,

  ARC_Unexpected,

};





/*
######################################################################

Variables
======================================================================

######################################################################
*/





#if _Debug

  UINT DebugPrintLevel = 9; // Debug importance level

#endif // _Debug





/*
######################################################################

Helper functions
======================================================================

######################################################################
*/





bool IsNonEmptyString (PCTSTR const p) { return (*p != L'\0'); }





void _cdecl Info (PCTSTR const Format, ...) {

  va_list Args;

  va_start (Args, Format);
  vfwprintf (stdout, Format, Args);
  fputws (L"\n", stdout);
  va_end (Args);
  
}





void _cdecl ShowError (PCTSTR const Format, ...) {

  fputws (L"***** ", stderr);

  va_list Args;

  va_start (Args, Format);
  vfwprintf (stderr, Format, Args);
  va_end (Args);
  
  fputws (L"\n", stderr);

}





#if _Debug





/*
Debug print with arglist
======================================================================
*/

void Debug (UINT const Level, PCWSTR const Fmt, va_list const List) {

  if (Level >= DebugPrintLevel) {

    if (Level >= 9) {

      fwprintf (stdout, L"***** ");

    }

    vfwprintf (stdout, Fmt, List);

    fputws (L"\n", stdout);

  }

}





#endif // _Debug





/*
Debug print with variable arguments
======================================================================
*/

void _cdecl Debug (UINT const Level, PCWSTR const Fmt, ...) {

#if _Debug

  va_list List;

  if (Level >= DebugPrintLevel) {

    va_start (List, Fmt);
    Debug (Level, Fmt, List);
    va_end (List);

  }

#else // _Debug

  Unreferenced (Level && Fmt);

#endif // _Debug

}





/*
Obtain a textual error description
======================================================================
*/

static PCWSTR ErrorText (DWORD const Code) {

  static wchar_t Text [256];

  DWORD const Err = GetLastError ();

  wsprintf (
    Text,
    L"%u/%u - ",
    HRESULT_FACILITY (Code), HRESULT_CODE (Code)
  );

  LocSize const Offset = static_cast <LocSize> (wcslen (Text));

  wchar_t * cp = Text + Offset;
  LocSize const Avail = NumArrayElems (Text) - Offset - 1;

  FormatMessage (
    FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS | FORMAT_MESSAGE_MAX_WIDTH_MASK,
    nullptr,
    Code,
    MAKELANGID (LANG_NEUTRAL, SUBLANG_DEFAULT),
    cp,
    static_cast <UINT> (Avail),
    nullptr 
  );

  cp += wcslen (cp) - 1;

  if (*cp == ' ') {

    *cp = '\0';

  }

  SetLastError (Err);

  return Text;

}





/*
A gate for HRESULT
======================================================================
*/

static PCWSTR ErrorText (HRESULT const Code) {

  return ErrorText (static_cast <DWORD> (Code));

}





/*
Convert a GUID to a string
======================================================================

GUID string size is 36.

*/

PTSTR GuidText (PTSTR const Buffer, LocSize const MaxLen, GUID const & Guid) {

  static wchar_t InternalBuffer [40];

  PTSTR const ActualBuffer = (Buffer != nullptr)? Buffer : InternalBuffer;
  LocSize const ActualMaxLen = (Buffer != nullptr)? MaxLen : NumArrayElems (InternalBuffer);

  wchar_t Str [40];

  if (&Guid != nullptr) {

    wsprintf (
      Str,
      L"%08x-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x",
      Guid.Data1,
      Guid.Data2, Guid.Data3,
      Guid.Data4 [0], Guid.Data4 [1],
      Guid.Data4 [2], Guid.Data4 [3], Guid.Data4 [4],
      Guid.Data4 [5], Guid.Data4 [6], Guid.Data4 [7]
    );

  } else {

    wcscpy (Str, L"GUID_NULL");

  }

  LocSize const Len = static_cast <LocSize> (wcslen (Str));
  LocSize const ActualLen = min (Len, ActualMaxLen - 1);

  wcsncpy (ActualBuffer, Str, ActualLen);

  ActualBuffer [ActualLen] = L'\0';

  return ActualBuffer;

}





/*
######################################################################

Device class implementation
======================================================================

######################################################################
*/





/*
Constructor
======================================================================
*/

Device::Device () {

  DL = 0;

}





/*
Destructor
======================================================================
*/

Device::~Device () {

  DeleteList ();

}





/*
Delete device list
======================================================================
*/

void Device::DeleteList () {

  if (DL != 0) {

    Debug (6, L"Deleting device list");

    SetupDiDestroyDeviceInfoList (DL);
    DL = 0;

  }

}





/*
Find the driver
======================================================================
*/

HRESULT Device::Find (PWSTR const ForIfPath) {

  Assert (DL == 0);

  HRESULT FinalRes = E_UNEXPECTED;

  {

    Debug (
      7,
      L"Searching for VAC driver in class/category %s",
      GuidText (nullptr, 0, __uuidof (ProductGuid))
    );

    // Get a list of devices bound to a given interface

    DL = SetupDiGetClassDevs (
      const_cast <GUID *> (&__uuidof (ProductGuid)),
      0,
      0,
      DIGCF_DEVICEINTERFACE | DIGCF_PRESENT
    );

    if (DL == INVALID_HANDLE_VALUE) {

      HRESULT const HR = HrFromSetupApi ();

      ShowError (L"Cannot get class device list (%s)", ErrorText (HR));

      DL = 0;
      ExitWithRes (HR);

    }

    SP_DEVICE_INTERFACE_DATA IfData;

    RtlZeroMemory (&IfData, sizeof (IfData));

    IfData.cbSize = sizeof (IfData);

    BOOL Res;

    // Get first interface data

    Res = SetupDiEnumDeviceInterfaces (
      DL, nullptr,
      const_cast <GUID *> (&__uuidof (ProductGuid)), 0, &IfData
    );

    if (!Res) {

      HRESULT const HR = HrFromSetupApi ();

      if (HR == HrFromW32 (ERROR_NO_MORE_ITEMS)) {

        ShowError (L"Driver not found");

        ExitWithRes (S_FALSE);

      } else {

        ShowError (L"Cannot get interface data (%s)", ErrorText (HR));

        ExitWithRes (HR);

      }

    }

    struct IfDetail : public SP_DEVICE_INTERFACE_DETAIL_DATA {

      BYTE VarPart [MAX_PATH];
    
    } IfDetData;

    RtlZeroMemory (&IfDetData, sizeof (IfDetData));

    IfDetData.cbSize = sizeof (SP_DEVICE_INTERFACE_DETAIL_DATA);

    RtlZeroMemory (&DI, sizeof (DI));

    DI.cbSize = sizeof (DI);

    // Get interface details

    Res = SetupDiGetDeviceInterfaceDetail (
      DL,
      &IfData,
      &IfDetData,
      sizeof (IfDetData),
      0,
      &DI
    );

    if (!Res) {

      HRESULT const HR = HrFromSetupApi ();

      ShowError (L"Cannot get interface details (%s)", ErrorText (HR));

      ExitWithRes (HR);

    }

    Debug (6, L"Driver interface: %s", IfDetData.DevicePath);

    if (ForIfPath) {

      wcscpy (ForIfPath, IfDetData.DevicePath);

    }

    FinalRes = S_OK;

  }

Exit:

  if (FinalRes != S_OK) {

    DeleteList ();

  }

  return FinalRes;

}





/*
Change device property
======================================================================
*/

HRESULT Device::ChangeProperty (DWORD const State, DWORD const Scope) {

  HRESULT FinalRes = E_UNEXPECTED;

  SP_PROPCHANGE_PARAMS PCP;

  PCP.ClassInstallHeader.cbSize = sizeof (PCP.ClassInstallHeader);
  PCP.ClassInstallHeader.InstallFunction = DIF_PROPERTYCHANGE;
  PCP.StateChange = State;
  PCP.Scope = Scope;
  PCP.HwProfile = 0;

  {

    HRESULT HR;

    Debug (6, L"Setting property change parameters");

    if (
      !SetupDiSetClassInstallParams (
        DL,
        &DI,
        &PCP.ClassInstallHeader,
        sizeof (PCP)
      )
    ) {

      HR = HrFromSetupApi ();

      ShowError (
        L"Cannot set propchange params: State=%u, Scope=%u (%s)",
        State, Scope, ErrorText (HR)
      );

      ExitWithRes (HR);

    }

    Debug (6, L"Issuing property change request");

    if (!SetupDiCallClassInstaller (DIF_PROPERTYCHANGE, DL, &DI)) {

      HR = HrFromSetupApi ();

      ShowError (L"Cannot change device property (%s)", ErrorText (HR));

      ExitWithRes (HR);

    }

    FinalRes = S_OK;

  }

Exit:

  return FinalRes;

}





/*
Restart device (reload driver)
======================================================================
*/

HRESULT Device::Restart () {

  // Administrator rights are required to restart the driver. To change
  // parameters without driver restart, no special rights are requred.

  HRESULT FinalRes = E_UNEXPECTED;

  Debug (6, L"Restarting driver");

  {
    
    HRESULT HR;

    HR = ChangeProperty (DICS_PROPCHANGE, DICS_FLAG_GLOBAL);

    if (FAILED (HR)) {

      ShowError (L"Cannot issue property change command (%s)", ErrorText (HR));

      ExitWithRes (HR);

    }

    SP_DEVINSTALL_PARAMS DIP;

    DIP.cbSize = sizeof (DIP);

    if (!SetupDiGetDeviceInstallParams (DL, &DI, &DIP)) {

      ShowError (L"Cannot get device status (%s)", ErrorText (HR));

      ExitWithRes (HR);

    }

    if (DIP.Flags & DI_NEEDRESTART) {

      Debug (7, L"Restart is required");

    } else if (DIP.Flags & DI_NEEDREBOOT) {

      Debug (7, L"Reboot is required");

    } else {

      Debug (7, L"Driver restarted");

    }

    FinalRes = S_OK;

  }

Exit:

  return FinalRes;

}





/*
######################################################################

ControlInterface class implementation
======================================================================

######################################################################
*/





/*
Constructor
==============
*/

ControlInterface::ControlInterface () {

  DriverHandle = 0;

}





/*
Destructor
======================================================================
*/

ControlInterface::~ControlInterface () {

  Close ();

}





/*
Open driver's control interface
======================================================================
*/

HRESULT ControlInterface::Open () {

  Assert (DriverHandle == 0);

  HRESULT FinalRes = E_UNEXPECTED;

  {

    HRESULT HR;

    wchar_t ControlInterfacePath [MAX_PATH];

    HR = Dev.Find (ControlInterfacePath);

    if (HR != S_OK) {

      ExitWithRes (HR);

    }

    // Append the control interface GUID

    wcscat (ControlInterfacePath, L"\\");
    wcscat (ControlInterfacePath, _UT (ApiInterfaceGuidStr));

    Debug (6, L"Opening %s", ControlInterfacePath);

    Assert (DriverHandle == 0);

    DriverHandle = CreateFile (
      ControlInterfacePath, GENERIC_READ | GENERIC_WRITE, 0, 0, OPEN_EXISTING, 0, 0
    );

    if (DriverHandle == INVALID_HANDLE_VALUE) {

      DriverHandle = 0;
      HR = HrFromW32 ();

      ShowError (L"Cannot open driver (%s)", ErrorText (HR));

      ExitWithRes (HR);

    }

    Debug (7, L"Control interface opened");

    FinalRes = S_OK;

  }

Exit:

  return FinalRes;

}





/*
Close driver interface
======================================================================
*/

void ControlInterface::Close () {

  if (DriverHandle != 0) {

    Debug (6, L"Closing driver interface");

    CloseHandle (DriverHandle);
    DriverHandle = 0;

  }

}





/*
Send an IOCTL request to the driver
======================================================================
*/

HRESULT ControlInterface::IoCtl (
  DWORD const CtlCode,
  DriverReq & DR,
  DWORD const ReqSize,
  PVOID const Data2,
  DWORD const Data2Size,
  DWORD * RetSize
) const {

  DWORD LocRetSize;

  HRESULT FinalRes = E_UNEXPECTED;

  {

    HRESULT HR;

    if (RetSize == nullptr) {

      RetSize = &LocRetSize;

    }

    Debug (5, L"Issuing IOCTL with CC=%X", CtlCode);

    Assert (DriverHandle != 0);

    DR.ApiVer = ApiVersion;

    BOOL const Res = DeviceIoControl (
      DriverHandle,
      CtlCode,
      const_cast <DriverReq *> (&DR), ReqSize,
      Data2, Data2Size,
      RetSize,
      nullptr
    );


    HR = HrFromW32 (GetLastError ());

    Debug (4, L"IoCtl returned %u, HR=%#x", Res, HR);

    if (!Res) {
    
      Debug (9, L"IoCtl failed (%s)", ErrorText (HR));

      ExitWithRes (HR);

    }

    FinalRes = S_OK;

  }

Exit:

  return FinalRes;

}





/*
Request driver information
======================================================================
*/

HRESULT ControlInterface::GetDriverInfo (DriverInfo & DI) const {

  Debug (5, L"GetDriverInfo");

  DriverInfoReq R;

  HRESULT const HR = IoCtl (IoCtl_Local_GetDriverInfo, R, sizeof (R), &DI, sizeof (DI));

  if (FAILED (HR)) {

    ShowError (L"Cannot get driver info (%s)", ErrorText (HR));

  }

  return HR;

}





/*
Send number of cables change request
======================================================================
*/

HRESULT ControlInterface::SetNumCables (UINT const N) {

  Debug (7, L"SetNumCables (%u)", N);

  DriverSetNumCablesReq R;

  R.NumCables = N;

  HRESULT const HR = IoCtl (IoCtl_Local_SetNumCables, R, sizeof (R), nullptr, 0);

  if (FAILED (HR)) {

    ShowError (L"Cannot set number of cables to %u (%s)", N, ErrorText (HR));

  }

  return HR;

}





/*
Set number of cables
======================================================================
*/

HRESULT ControlInterface::SetNumCablesAndRestart (UINT const NumCables) {

  HRESULT FinalRes = E_UNEXPECTED;

  {

    HRESULT HR;

    HR = SetNumCables (NumCables);

    if (FAILED (HR)) {

      ExitWithRes (HR);

    }

    DriverInfo DI;

    HR = GetDriverInfo (DI);

    if (FAILED (HR)) {

      ExitWithRes (HR);

    }

    if (TestBits (DI.Flags, DriverFlags::RestartRequired)) {

      Close ();

      Dev.Restart ();

      Dev.DeleteList ();

      HR = Open ();

      if (HR != S_OK) {

        ExitWithRes (HrFromW32 (ERROR_DEVICE_NOT_AVAILABLE));

      }

    }

    FinalRes = S_OK;

  }

Exit:

  return FinalRes;

}





/*
Set connected source lines mask
======================================================================
*/

HRESULT ControlInterface::SetConnSourceLinesMask (UINT const Cable, UINT const Mask, UINT const Flags) const {

  Debug (7, L"Cable %u: SetConnSourceLinesMask (%#x)", Cable, Mask);

  Assert (Cable != 0);

  CableSetConnectedSourceLinesMaskExReq R;

  R.CableNum = Cable - 1;
  R.ConnectedSourceLinesMask = Mask;
  R.Flags = Flags;

  HRESULT const HR = IoCtl (
    IoCtl_Local_SetConnectedSourceLinesMask,
    R, (Flags != 0)? sizeof (R) : sizeof (CableSetConnectedSourceLinesMaskReq),
    nullptr, 0
  );

  if (FAILED (HR)) {

    ShowError (
      L"Cable %u: cannot set connected source lines mask to %#x (%s)",
      Cable, Mask, ErrorText (HR)
    );

  }

  return HR;

}





/*
Set connected destination lines mask
======================================================================
*/

HRESULT ControlInterface::SetConnDestLinesMask (UINT const Cable, UINT const Mask) const {

  Debug (7, L"Cable %u: SetConnDestLinesMask (%#x)", Cable, Mask);

  Assert (Cable != 0);

  CableSetConnectedDestLinesMaskReq R;

  R.CableNum = Cable - 1;
  R.ConnectedDestLinesMask = Mask;

  HRESULT const HR = IoCtl (IoCtl_Local_SetConnectedDestLinesMask, R, sizeof (R), nullptr, 0);

  if (FAILED (HR)) {

    ShowError (
      L"Cable %u: cannot set connected destination lines mask to %#x (%s)",
      Cable, Mask, ErrorText (HR)
    );

  }

  return HR;

}





/*
######################################################################

Global functions
======================================================================

######################################################################
*/





/*
Command: get driver version 
======================================================================
*/

AppResultCodes Command_Version (UINT const NumArgs, PCTSTR const * const Args) {

  AppResultCodes FinalRes = ARC_Unexpected;

  ControlInterface API;

  {

    HRESULT HR;

    if (NumArgs != 0) {

      ShowError (L"Extra parameter in command line - \"%s\"", Args [0]);

      ExitWithRes (ARC_CommandLineError);

    }

    HR = API.Open ();

    if (HR != S_OK) {

      ExitWithRes (ARC_DriverNotFound);

    }

    DriverInfo DI;

    HR = API.GetDriverInfo (DI);

    if (FAILED (HR)) {

      ExitWithRes (ARC_ApiError);

    }

    Info (
      L"Driver version: %u.%u.%u.%u, %s, %u cables",
      DI.VerMajor, DI.VerMinor, DI.VerRev, DI.VerBuild,
      TestBits (DI.Flags, DriverFlags::Trial)? L"trial" : L"full",
      DI.NumCables
    );

    FinalRes = ARC_Success;

  }

Exit:

  return FinalRes;

}





/*
Command: set number of cables
======================================================================
*/

AppResultCodes Command_SetNumberOfCables (UINT const NumArgs, PCTSTR const * const Args) {

  AppResultCodes FinalRes = ARC_Unexpected;

  ControlInterface API;

  {

    if (NumArgs > 1) {

      ShowError (L"Extra parameter in command line - \"%s\"", Args [1]);

      ExitWithRes (ARC_CommandLineError);

    } else if (NumArgs < 1) {

      ShowError (L"Number of cables not specified");

      ExitWithRes (ARC_CommandLineError);

    }

    HRESULT HR;

    PTSTR EndPtr;

    UINT const Num = wcstoul (Args [0], &EndPtr, 10);

    Assert (EndPtr != nullptr);

    if (IsNonEmptyString (EndPtr) || Num == 0 || Num > 256) {

      ShowError (L"Invalid number of cables");

      ExitWithRes (ARC_CommandLineError);

    }

    HR = API.Open ();

    if (HR != S_OK) {

      ExitWithRes (ARC_DriverNotFound);

    }

    DriverInfo DI;

    HR = API.GetDriverInfo (DI);

    if (FAILED (HR)) {

      ExitWithRes (ARC_ApiError);

    }

    if (Num == DI.NumCables) {

      Info (L"Number of cables already set to %u", Num);

      ExitWithRes (ARC_Success);

    }

#ifndef _M_X64

    BOOL Wow64;

    if (!IsWow64Process (GetCurrentProcess (), &Wow64)) {

      HR = HrFromW32 ();

      ShowError (L"Cannot query WOW64 status (%s)", ErrorText (HR));

      ExitWithRes (ARC_ApiError);

    }

    if (Wow64) {

      ShowError (L"To set number of cables in 64-bit system, use 64-bit executable");

      ExitWithRes (ARC_NotSupported);

    }

#endif

    HR = API.SetNumCablesAndRestart (Num);

    if (FAILED (HR)) {

      ExitWithRes (ARC_ApiError);

    }

    HR = API.GetDriverInfo (DI);

    if (FAILED (HR)) {

      ExitWithRes (ARC_ApiError);

    }

    Info (L"New number of cables: %u", DI.NumCables);

    FinalRes = ARC_Success;

  }

Exit:

  return FinalRes;

}





/*
Command: set mask of connected source lines
======================================================================
*/

AppResultCodes Command_SetConnSourceLinesMask (UINT const NumArgs, PCTSTR const * const Args) {

  AppResultCodes FinalRes = ARC_Unexpected;

  ControlInterface API;

  {

    HRESULT HR;

    if (NumArgs > 3) {

      ShowError (L"Extra parameter in command line - \"%s\"", Args [2]);

      ExitWithRes (ARC_CommandLineError);

    } else if (NumArgs < 1) {

      ShowError (L"Cable number not specified");

      ExitWithRes (ARC_CommandLineError);

    } else if (NumArgs < 2) {

      ShowError (L"Connected source lines mask not specified");

      ExitWithRes (ARC_CommandLineError);

    }

    PTSTR EndPtr;

    UINT const Cable = wcstoul (Args [0], &EndPtr, 10);

    Assert (EndPtr != nullptr);

    if (IsNonEmptyString (EndPtr) || Cable == 0 || Cable > 256) {

      ShowError (L"Invalid cable number %u", Cable);

      ExitWithRes (ARC_CommandLineError);

    }

    UINT const Mask = wcstoul (Args [1], &EndPtr, 10);

    Assert (EndPtr != nullptr);

    if (IsNonEmptyString (EndPtr) || TestBits (Mask, ~((1u << SourceLine::Types::Total) - 1))) {

      ShowError (L"Invalid connected source lines mask %#x", Mask);

      ExitWithRes (ARC_CommandLineError);

    }

    UINT Flags = 0;

    if (NumArgs == 3) {

      Flags = wcstoul (Args [2], &EndPtr, 10);

      Assert (EndPtr != nullptr);

      if (IsNonEmptyString (EndPtr) || TestBits (Flags, ~((1u << SourceLine::Types::Total) - 1))) {

        ShowError (L"Invalid connected source lines flags %#x", Flags);

        ExitWithRes (ARC_CommandLineError);

      }

    }

    HR = API.Open ();

    if (HR != S_OK) {

      ExitWithRes (ARC_DriverNotFound);

    }

    HR = API.SetConnSourceLinesMask (Cable, Mask, Flags);

    if (FAILED (HR)) {

      ExitWithRes (ARC_ApiError);

    }

    Info (L"Cable %u: connected source lines mask set to %#x", Cable, Mask);

    FinalRes = ARC_Success;

  }

Exit:

  return FinalRes;

}





/*
Command: set mask of connected destination lines
======================================================================
*/

AppResultCodes Command_SetConnDestLinesMask (UINT const NumArgs, PCTSTR const * const Args) {

  AppResultCodes FinalRes = ARC_Unexpected;

  ControlInterface API;

  {

    if (NumArgs > 2) {

      ShowError (L"Extra parameter in command line - \"%s\"", Args [2]);

      ExitWithRes (ARC_CommandLineError);

    } else if (NumArgs < 1) {

      ShowError (L"Cable number not specified");

      ExitWithRes (ARC_CommandLineError);

    } else if (NumArgs < 2) {

      ShowError (L"Connected destination lines mask not specified");

      ExitWithRes (ARC_CommandLineError);

    }

    HRESULT HR;

    PTSTR EndPtr;

    UINT const Cable = wcstoul (Args [0], &EndPtr, 10);

    Assert (EndPtr != nullptr);

    if (IsNonEmptyString (EndPtr) || Cable == 0 || Cable > 256) {

      ShowError (L"Invalid cable number %u", Cable);

      ExitWithRes (ARC_CommandLineError);

    }

    UINT const Mask = wcstoul (Args [1], &EndPtr, 10);

    Assert (EndPtr != nullptr);

    if (IsNonEmptyString (EndPtr) || Mask > 1) {

      ShowError (L"Invalid connected destination lines mask %#x", Mask);

      ExitWithRes (ARC_CommandLineError);

    }

    HR = API.Open ();

    if (HR != S_OK) {

      ExitWithRes (ARC_DriverNotFound);

    }

    HR = API.SetConnDestLinesMask (Cable, Mask);

    if (FAILED (HR)) {

      ExitWithRes (ARC_ApiError);

    }

    Info (L"Cable %u: connected destination lines mask set to %#x", Cable, Mask);

    FinalRes = ARC_Success;

  }

Exit:

  return FinalRes;

}





/*
Main function
================
*/

int _cdecl wmain (int const ArgC, PCTSTR const ArgV []) {

  AppResultCodes FinalRes = ARC_Unexpected;

  {

    if (ArgC < 2) {

      Info (
        L"Virtual Audio Cable 4 API usage demonstration (version " _US (ApiVersion) L")\n"
        L"\n"
        L"Command line: [<options>] <command> [<parameters>]\n"
        L"\n"
        L"Options:\n"
#if _Debug
        L"\n"
        L"-v - verbose.\n"
#endif // _Debug
        L"\n"
        L"Commands:\n"
        L"\n"
        L"version - show driver version.\n"
        L"setnumcables <n> - set number of cables.\n"
        L"setconnsrclines <cable> <mask> [<flags>] - set connected source lines mask.\n"
        L"setconndstlines <cable> <mask> - set connected destination lines mask.\n"
      );

      ExitWithRes (ARC_CommandLineError);

    }



    UINT NumArgs = static_cast <UINT> (ArgC - 1);
    PCTSTR const * Args = ArgV + 1;



#if _Debug

    if (wcscmp (*Args, L"-v") == 0) {

      --NumArgs;
      ++Args;

      DebugPrintLevel = 5;

    }

#endif // _Debug



    if (NumArgs == 0) {

      ShowError (L"Command not specified");

      ExitWithRes (ARC_CommandLineError);

    }



    PCTSTR const Command = *Args++;

    --NumArgs;

    if (wcscmp (Command, L"version") == 0) {

      FinalRes = Command_Version (NumArgs, Args);

    } else if (wcscmp (Command, L"setnumcables") == 0) {

      FinalRes = Command_SetNumberOfCables (NumArgs, Args);

    } else if (wcscmp (Command, L"setconnsrclines") == 0) {

      FinalRes = Command_SetConnSourceLinesMask (NumArgs, Args);

    } else if (wcscmp (Command, L"setconndstlines") == 0) {

      FinalRes = Command_SetConnDestLinesMask (NumArgs, Args);

    } else {

      ShowError (L"Invalid command \"%s\"", Command);

      ExitWithRes (ARC_CommandLineError);

    }



  }

Exit:

  return FinalRes;

}
