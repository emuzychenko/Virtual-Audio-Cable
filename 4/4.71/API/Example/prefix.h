__pragma (warning (disable: 4480))



#define _CRT_SECURE_NO_DEPRECATE
#define _CRT_NONSTDC_NO_DEPRECATE
#define STRICT



#define _UStrX(x) L#x
#define _US(x) _UStrX (x)

#define _UStrX2(x) L ## x
#define _UT(x) _UStrX2 (x)

#define NumArrayElems(a) (sizeof (a) / sizeof (*a))


#define Unreferenced (void)


#if _MSC_VER < 1600

  #define nullptr 0

#endif


#ifdef _DEBUG

  #define _Debug 1

#else

  #define _Debug 0

#endif



#define Assert(Cond) if (!(Cond)) { \
  fwprintf (stderr, L"Assertion failed: %s, \"%s\", %u", L#Cond, _US (__FILE__), __LINE__); \
}



#define SetBits(v,m) ((v) |= (m))
#define ResetBits(v,m) ((v) &= ~(m))
#define TestBits(e,m) ((e) & (m))



#define ExitWithRes(r) FinalRes = r; goto Exit;
