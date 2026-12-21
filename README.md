Additional resources for the [Virtual Audio Cable (VAC)](https://vac.muzychenko.net) are available here.

API\VACAPI.h - C++ header file defining [driver proprietary API](https://vac.muzychenko.net/en/manual/api.htm) functions and formats.

API\Example - a simple C++ example of driver API usage.

The example can be built using MS VC++ compiler version 15.00 (from VS 2008 or WDK 7/6.1.7600) or higher:

cl /W4 /WX /Ox /D UNICODE /D _UNICODE vacapi.cpp
