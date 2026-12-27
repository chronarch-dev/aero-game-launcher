// Aero Game Launcher - the unit test runner, shared by every tests\test_*.cpp. AERO_CHECK counts and prints the failures;
// main.cpp runs every module and returns 0 only if all passed.
#pragma once

namespace aero::test {

void Check(bool ok, const char* what, const char* file, int line);
void Sarite(int n, const char* deCe);  // checks this PC cannot run: counted, and said on the last line with the reason
int Rulate();                          // the checks run so far
int Picate();                          // ... and those that failed
// A copy of AeroTests.exe under another name stands for a program of ours that a test has something start: it writes its command line to
// "<itself>.line", and where it ran to "<itself>.where", and ends (with --stay, only after a minute). false = this is AeroTests itself (test_reparatii.cpp)
bool LasaLinia();

// one function per module; main.cpp calls them in order
void TestSarituri();  // no test leaves early without saying so (the sources of the tests)
void TestBuildInfo();
void TestWindows();
void TestCore();  // SHA-256, Ed25519, JSON, ZIP, update packages, files, registry
void TestPe();    // the EXE detection against tools/exe_probe.py (tests\pe)
void TestI18n();  // the interface languages (English + Romanian)
void TestUpdate();  // packages made by tools/agupdate.py (tests\update)
void TestStari();   // the 440 states a power cut can leave in the middle of an update or a repair (tests\update\states.json)
void TestReparatii();  // an update disturbed while it works: a second updater, a file held or changed, a repair that fails too
void TestCai();     // the longest folder the launcher may be in: the limits, tried on the disk one character under, at and over
void TestOnline();  // the online check against a server on 127.0.0.1 (the feed, the download, every refusal)
void TestInstalator();  // the full installer's work and the uninstaller's files, in a folder next to AeroTests.exe (no registry)
void TestSetup();       // the installer's windows, opened hidden: the texts, the button, Esc and Alt+F4 while it works
void TestLive();        // the selftest's upd.live checks on a folder made as the live update test leaves it, then broken one way at a time
void TestWin7();        // the Windows 7 test's readers: wmic / dxdiag files, the PC line and fingerprint, the history, ASCII
void TestJonctiune();   // fs.inside against a junction (only on the work PC, in a folder that is not published)
void TestGfx();     // the draw list, the atlas, the software rasterizer, PNG
void TestText();    // DirectWrite through our renderer: measuring, clipped texts, alignment, links, glyph cache
void TestMotoare(); // Direct3D 11 / Direct3D 9 / software: the same scenes, compared with the software rasterizer
void TestApp();     // the command line, settings, data folder, library (classifier + a scan of a test folder)
void TestUi();      // the interface: modes per video card, no clipped text on any page, clicks, keys, links
void TestIconita();  // the icon file: every size, clear corners, a bright "A"
void TestCifre();    // the arithmetic of the requirements report, on numbers written by hand
void TestCerinte();  // the requirements report: when it refuses, what becomes of the runs, what it writes
void TestTimpi();    // whose the processor time of the PC was: ours, the measured programs', dwm.exe's, the others'
void TestPlaca();    // for whom the video card worked: everybody, one program, the others
void TestUnealta();  // the requirements tool from end to end, on a program that answers as the launcher does, or lies
void TestConsum();   // the requirements tool's readings of a program that uses a known amount (Consum.h)

}  // namespace aero::test

#define AERO_CHECK(expr) ::aero::test::Check((expr), #expr, __FILE__, __LINE__)
