namespace VirtualAudioCable {





/*
######################################################################

Types/classes
================

######################################################################
*/





typedef UINT LocSize;           // Type of local object size





class Device {

  HDEVINFO DL;
  SP_DEVINFO_DATA DI;

  HRESULT ChangeProperty (DWORD State, DWORD Scope);

  public:

  Device ();
  ~Device ();
    
  void DeleteList ();

  HRESULT Find (PWSTR ForIfPath);
  HRESULT Restart ();

};




class ControlInterface {

  Device Dev;
  HANDLE DriverHandle;

  HRESULT SetNumCables (UINT const N);

  public:

  ControlInterface ();
  ~ControlInterface ();

  HRESULT Open ();
  void Close ();

  HRESULT IoCtl (
    DWORD const CtlCode,
    DriverReq & DR,
    DWORD const ReqSize,
    PVOID const Data2,
    DWORD const Data2Size,
    DWORD * RetSize = nullptr
  ) const;

  HRESULT GetDriverInfo (DriverInfo & DI) const;

  HRESULT SetNumCablesAndRestart (UINT const NumCables);

  HRESULT SetConnSourceLinesMask (UINT const Cable, UINT const Mask, UINT const Flags = 0) const;
  HRESULT SetConnDestLinesMask (UINT const Cable, UINT const Mask) const;

};





HRESULT __forceinline HrFromW32 (UINT const Code) {
  HRESULT const HR = HRESULT_FROM_WIN32 (Code);
  return HR;
}

HRESULT __forceinline HrFromW32 () {
  UINT const Code = GetLastError ();
  return HrFromW32 (Code);
}

HRESULT __forceinline HrFromReg (LONG const Code) {
  HRESULT const HR = HRESULT_FROM_WIN32 (static_cast <UINT> (Code));
  return HR;
}

HRESULT __forceinline HrFromSetupApi (UINT const Code) {
  HRESULT const HR = HRESULT_FROM_SETUPAPI (Code);
  return HR;
}

HRESULT __forceinline HrFromSetupApi () {
  UINT const Code = GetLastError ();
  return HrFromSetupApi (Code);
}





} // namespace
