add_library(mrlogs logs.cpp dump.cpp windows.cpp logfile.cpp)
target_include_directories(mrlogs PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(mrlogs PRIVATE project_options mrcommon mrfs)
target_link_libraries(mrlogs PUBLIC glm::glm)
