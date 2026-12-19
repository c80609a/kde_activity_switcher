add_executable(test_MruModel
    test_MruModel.cpp
    ${CMAKE_SOURCE_DIR}/src/MruModel.cpp
)
target_include_directories(test_MruModel PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(test_MruModel Qt6::Test Qt6::Core)
add_test(NAME MruModel COMMAND test_MruModel)

add_executable(test_PickerStateMachine
    test_PickerStateMachine.cpp
    ${CMAKE_SOURCE_DIR}/src/PickerStateMachine.cpp
)
target_include_directories(test_PickerStateMachine PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(test_PickerStateMachine Qt6::Test Qt6::Core)
add_test(NAME PickerStateMachine COMMAND test_PickerStateMachine)
