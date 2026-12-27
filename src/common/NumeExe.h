// Aero Game Launcher - the file names of our programs, in one place, for the C++ and for the resource compiler.
// The launcher's is not the product's name: Windows 7 has a rule for "*launch*.exe" and puts its compatibility layer (apphelp.dll, AcLayers.dll) on every program
// named so, before the program's first line. The layer brings along DLLs that Windows looks for next to the exe first (MPR, SspiCli, USERENV, WINSPOOL.DRV, profapi),
// and what such a program starts, a game too, gets the layer as well. So no .exe of ours may have "launch" in its name: tools/pe_check.py and start.shim look at it.
// The linker's name for the file is in AeroGameLauncher.vcxproj (TargetName), the installer's in tools/new_release.py; TestNumeleNoastre compares them with these
#ifndef AERO_NUME_EXE_H
#define AERO_NUME_EXE_H

#define AERO_EXE "AeroGame.exe"
#define AERO_EXE_INSTALATOR "AeroGame_V"  // what the full installer's name begins with: AeroGame_V1.0_Build1_ALEXANDRIA_x64.exe

#endif
