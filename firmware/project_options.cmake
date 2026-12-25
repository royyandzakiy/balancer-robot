# project_options.cmake — host test build options (defaults; override with -D or a preset)

option(BUILD_TESTING "Build the GTest suite under test/unit" ON)
option(ENABLE_SANITIZERS "ASan + UBSan on the tests (GCC/Clang)" OFF)
option(ENABLE_STRICT_COMPILER "Warnings become errors" ON)
