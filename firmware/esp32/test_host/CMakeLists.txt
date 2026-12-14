cmake_minimum_required(VERSION 3.16)
project(receiver_esp32c6_host_tests C)
enable_testing()

set(CMAKE_C_STANDARD 11)
set(COMP ${CMAKE_CURRENT_SOURCE_DIR}/../components)
set(CORE
    ${COMP}/app_range/range_fsm.c
    ${COMP}/app_range/range_m_est.c
    ${COMP}/can_link/can_codec.c
    ${COMP}/app_safety/hv_gate.c
    ${COMP}/drv_mcp4728/mcp4728_logic.c)

# One executable per test file, one ctest entry each (TH_MAIN in each file).
foreach(t test_can_codec test_range_fsm test_range_m_est test_hv_gate test_hv_gate_plant test_dac_prov)
    add_executable(${t} ${t}.c ${CORE})
    target_include_directories(${t} PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${COMP}/app_range/include
        ${COMP}/can_link/include
        ${COMP}/app_safety/include
        ${COMP}/board/include
        ${COMP}/drv_mcp4728/include)
    target_compile_options(${t} PRIVATE -Wall -Wextra)
    target_link_libraries(${t} PRIVATE m)
    add_test(NAME ${t} COMMAND ${t})
endforeach()

# The same dynamic plant against the pre-decision-19 constants: this build must FAIL to reach ON cleanly
# at every target (the test asserts that), which documents why the old numbers had to go.
add_executable(test_hv_gate_plant_old test_hv_gate_plant.c ${CORE})
target_include_directories(test_hv_gate_plant_old PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR} ${COMP}/app_range/include ${COMP}/can_link/include
    ${COMP}/app_safety/include ${COMP}/board/include ${COMP}/drv_mcp4728/include)
target_compile_definitions(test_hv_gate_plant_old PRIVATE EXPECT_FAILURE
    BOARD_HV_V_PER_CODE=0.01495f BOARD_HV_V_AT_SAFE_CODE=104.0f BOARD_HV_V_AT_SAFE_CODE_COLD=104.0f
    HVG_LOOP_GAIN=1.0f HVG_MAX_STEP_CODES=150 HVG_RAMP_TIMEOUT_MS=10000 HVG_NF_CODES=400)
target_compile_options(test_hv_gate_plant_old PRIVATE -Wall -Wextra)
target_link_libraries(test_hv_gate_plant_old PRIVATE m)
add_test(NAME test_hv_gate_plant_old COMMAND test_hv_gate_plant_old)

# Correct decision-19 constants but the original full-error (deadbeat) step: must also fail on the same plant.
add_executable(test_hv_gate_plant_deadbeat test_hv_gate_plant.c ${CORE})
target_include_directories(test_hv_gate_plant_deadbeat PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR} ${COMP}/app_range/include ${COMP}/can_link/include
    ${COMP}/app_safety/include ${COMP}/board/include ${COMP}/drv_mcp4728/include)
target_compile_definitions(test_hv_gate_plant_deadbeat PRIVATE EXPECT_FAILURE HVG_LOOP_GAIN=1.0f)
target_compile_options(test_hv_gate_plant_deadbeat PRIVATE -Wall -Wextra)
target_link_libraries(test_hv_gate_plant_deadbeat PRIVATE m)
add_test(NAME test_hv_gate_plant_deadbeat COMMAND test_hv_gate_plant_deadbeat)
