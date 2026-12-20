cmake_minimum_required(VERSION 3.20)
project(MiniGitWeek1 LANGUAGES CXX)
 
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
 
add_library(minigit_paths src/PathLab.cpp src/RepositoryPaths.cpp src/FileSystem.cpp src/MiniGitRepository.cpp src/CommandLineApp.cpp src/IndexTable.cpp src/HeadRef.cpp src/CommitStore.cpp)
target_include_directories(minigit_paths PUBLIC include)
 
add_executable(minigit src/main.cpp)
target_link_libraries(minigit PRIVATE minigit_paths)
 
include(CTest)
if(BUILD_TESTING)
    add_executable(path_lab_tests tests/PathLabTests.cpp)
    target_link_libraries(path_lab_tests PRIVATE minigit_paths)
    add_test(NAME path_lab_tests COMMAND path_lab_tests)
 
    add_executable(repository_paths_tests tests/RepositoryPathsTests.cpp)
    target_link_libraries(repository_paths_tests PRIVATE minigit_paths)
    add_test(NAME repository_paths_tests COMMAND repository_paths_tests)
 
    add_executable(filesystem_tests tests/FileSystemTests.cpp)
    target_link_libraries(filesystem_tests PRIVATE minigit_paths)
    add_test(NAME filesystem_tests COMMAND filesystem_tests)
 
    add_executable(minigit_repository_tests tests/MiniGitRepositoryTests.cpp)
    target_link_libraries(minigit_repository_tests PRIVATE minigit_paths)
    add_test(NAME minigit_repository_tests COMMAND minigit_repository_tests)
 
    add_executable(command_line_app_tests tests/CommandLineAppTests.cpp)
    target_link_libraries(command_line_app_tests PRIVATE minigit_paths)
    add_test(NAME command_line_app_tests COMMAND command_line_app_tests)
 
    add_executable(interface_headers_tests tests/InterfaceHeadersTests.cpp)
    target_link_libraries(interface_headers_tests PRIVATE minigit_paths)
    add_test(NAME interface_headers_tests COMMAND interface_headers_tests)
 
    # Integration test: runs the real minigit program in a scratch folder
    add_test(NAME minigit_init_integration
             COMMAND ${CMAKE_COMMAND}
                     -DMINIGIT=$<TARGET_FILE:minigit>
                     -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/init_integration
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/init_integration.cmake)
 
    add_test(NAME minigit_add_integration
             COMMAND ${CMAKE_COMMAND}
                     -DMINIGIT=$<TARGET_FILE:minigit>
                     -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/add_integration
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/add_integration.cmake)

                         add_test(NAME minigit_commit_log_integration
             COMMAND ${CMAKE_COMMAND}
                     -DMINIGIT=$<TARGET_FILE:minigit>
                     -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/commit_log_integration
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/commit_log_integration.cmake)
 
    add_executable(index_table_tests tests/IndexTableTests.cpp)
    target_link_libraries(index_table_tests PRIVATE minigit_paths)
    add_test(NAME index_table_tests COMMAND index_table_tests)
 
    add_executable(index_table_entries_tests tests/IndexTableEntriesTests.cpp)
    target_link_libraries(index_table_entries_tests PRIVATE minigit_paths)
    add_test(NAME index_table_entries_tests COMMAND index_table_entries_tests)
 
    add_executable(index_table_load_tests tests/IndexTableLoadTests.cpp)
    target_link_libraries(index_table_load_tests PRIVATE minigit_paths)
    add_test(NAME index_table_load_tests COMMAND index_table_load_tests)
    add_executable(index_table_save_tests tests/IndexTableSaveTests.cpp)
    target_link_libraries(index_table_save_tests PRIVATE minigit_paths)
    add_test(NAME index_table_save_tests COMMAND index_table_save_tests)

    add_executable(minigit_repository_commit_tests tests/MiniGitRepositoryCommitTests.cpp)
    target_link_libraries(minigit_repository_commit_tests PRIVATE minigit_paths)
    add_test(NAME minigit_repository_commit_tests COMMAND minigit_repository_commit_tests)

    add_executable(head_ref_tests tests/HeadRefTests.cpp)
    target_link_libraries(head_ref_tests PRIVATE minigit_paths)
    add_test(NAME head_ref_tests COMMAND head_ref_tests)

    add_executable(commit_store_tests tests/CommitStoreTests.cpp)
    target_link_libraries(commit_store_tests PRIVATE minigit_paths)
    add_test(NAME commit_store_tests COMMAND commit_store_tests)

    add_executable(commit_store_read_tests tests/CommitStoreReadTests.cpp)
    target_link_libraries(commit_store_read_tests PRIVATE minigit_paths)
    add_test(NAME commit_store_read_tests COMMAND commit_store_read_tests)

endif()
 