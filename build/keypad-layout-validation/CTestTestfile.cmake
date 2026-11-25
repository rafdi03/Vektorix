# CMake generated Testfile for 
# Source directory: C:/Users/Rafdi/OneDrive/Dokumen/Learn_C/Calculator_tech
# Build directory: C:/Users/Rafdi/OneDrive/Dokumen/Learn_C/Calculator_tech/build/keypad-layout-validation
# 
# This file includes the relevant testing commands required for 
# testing this directory and lists subdirectories to be tested as well.
add_test([=[VektorixCoreTests]=] "C:/Users/Rafdi/OneDrive/Dokumen/Learn_C/Calculator_tech/build/keypad-layout-validation/VektorixCoreTests.exe")
set_tests_properties([=[VektorixCoreTests]=] PROPERTIES  _BACKTRACE_TRIPLES "C:/Users/Rafdi/OneDrive/Dokumen/Learn_C/Calculator_tech/CMakeLists.txt;88;add_test;C:/Users/Rafdi/OneDrive/Dokumen/Learn_C/Calculator_tech/CMakeLists.txt;0;")
add_test([=[VektorixValidationTests]=] "C:/Users/Rafdi/OneDrive/Dokumen/Learn_C/Calculator_tech/build/keypad-layout-validation/VektorixValidationTests.exe")
set_tests_properties([=[VektorixValidationTests]=] PROPERTIES  _BACKTRACE_TRIPLES "C:/Users/Rafdi/OneDrive/Dokumen/Learn_C/Calculator_tech/CMakeLists.txt;93;add_test;C:/Users/Rafdi/OneDrive/Dokumen/Learn_C/Calculator_tech/CMakeLists.txt;0;")
subdirs("_deps/glfw-build")
