# Included by the GT4 engine's top-level project in a separate build directory.
# Pin GT3 directly so TT can consume fixes that landed after GT4's own pin.
if(NOT DEFINED GT3R_DIR)
    get_filename_component(GT3R_DIR "${CMAKE_CURRENT_LIST_DIR}/../engine/gt3r" ABSOLUTE)
endif()
add_executable(ttsurvey "${CMAKE_CURRENT_LIST_DIR}/survey.cpp")
target_compile_features(ttsurvey PRIVATE cxx_std_20)
target_include_directories(ttsurvey PRIVATE "${CMAKE_CURRENT_LIST_DIR}/../src")
target_link_libraries(ttsurvey PRIVATE gt4r_engine)

add_executable(ttunpack "${CMAKE_CURRENT_LIST_DIR}/unpack.cpp")
target_compile_features(ttunpack PRIVATE cxx_std_20)
target_link_libraries(ttunpack PRIVATE gt4r_engine)

add_library(tt_rig STATIC
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/bike_rig.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/rider_skin.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/rider_dimensions.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/rider_targets.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/rider_fall.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/rider_doll.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/rider_getup.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/rider_velocity.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/rider_feet.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/rider_grips.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/rider_arms.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/rider_lean.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/rider_torso.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/rider_editor.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/rider_gaze.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/rider_knee.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/rider_gesture.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/rider_opening.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/rider_clearance.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/rider_shift.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/rider_stride.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/rider_clip.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/rider_launch.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/rider_writeback.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/rider_walls.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/rider_joints.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/rider_constraints.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/rider_contacts.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/rider_solver.cpp")
target_compile_features(tt_rig PUBLIC cxx_std_20)
target_include_directories(tt_rig PUBLIC "${CMAKE_CURRENT_LIST_DIR}/../src")
target_link_libraries(tt_rig PUBLIC gt4r_engine)

add_executable(ttfit "${CMAKE_CURRENT_LIST_DIR}/fit.cpp")
target_link_libraries(ttfit PRIVATE tt_rig)

add_executable(tt_rig_test "${CMAKE_CURRENT_LIST_DIR}/../tests/test_bike_rig.cpp")
target_link_libraries(tt_rig_test PRIVATE tt_rig)
add_executable(tt_fall_test "${CMAKE_CURRENT_LIST_DIR}/../tests/test_fall.cpp")
target_link_libraries(tt_fall_test PRIVATE tt_rig)
add_executable(tt_rider_joints_test "${CMAKE_CURRENT_LIST_DIR}/../tests/test_rider_joints.cpp")
target_link_libraries(tt_rider_joints_test PRIVATE tt_rig)
add_executable(tt_rider_contacts_test "${CMAKE_CURRENT_LIST_DIR}/../tests/test_rider_contacts.cpp")
target_link_libraries(tt_rider_contacts_test PRIVATE tt_rig)
add_executable(tt_rider_constraints_test "${CMAKE_CURRENT_LIST_DIR}/../tests/test_rider_constraints.cpp")
target_link_libraries(tt_rider_constraints_test PRIVATE tt_rig)
foreach(phase IN ITEMS launch writeback walls velocity clip grips shift stride feet lean gaze knee gesture opening clearance)
    add_executable(tt_rider_${phase}_test "${CMAKE_CURRENT_LIST_DIR}/../tests/test_rider_${phase}.cpp")
    target_link_libraries(tt_rider_${phase}_test PRIVATE tt_rig)
endforeach()

add_library(tt_physics STATIC
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/events.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/menu_api.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/card.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/progress.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/saves.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/rider_edit.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/rider_profile.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/rider_card.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/rider_card_write.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/rider_card_garage.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/bike_session.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/bike_recovery.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/race_session.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/course_objects.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/race_grid.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/race_audio.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/replay_camera.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/ride_log.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/ghost_lap.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/rider_controls.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/rider_pose.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/rider_state.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/bike_ground.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/bike_rules.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/motorcycle.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/bike_wheel.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/bike_detail.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/bike_physics.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/bike_motion.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/bike_tire.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/bike_suspension.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/bike_body.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/bike_forces.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/bike_drive.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/bike_step.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/bike_cues.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/bike_controls.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/bike_events.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/bike_traffic.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/bike_driver.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/race_timing.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/race_judge.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/race_recording.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/race_input.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/race_device.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/bike_view.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/bike_joints.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/course_camera.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/bike_sparks.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/bike_particles.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/bike_hull.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/bike_contact.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/tt/bike_parameters.cpp")
target_link_libraries(tt_physics PUBLIC tt_rig)

add_executable(ttfloat "${CMAKE_CURRENT_LIST_DIR}/float.cpp")
target_compile_features(ttfloat PRIVATE cxx_std_20)
target_link_libraries(ttfloat PRIVATE gt3r_engine)

add_executable(ttphysics "${CMAKE_CURRENT_LIST_DIR}/physics.cpp")
target_link_libraries(ttphysics PRIVATE tt_physics)

add_executable(tt_physics_test "${CMAKE_CURRENT_LIST_DIR}/../tests/test_bike_physics.cpp")
target_link_libraries(tt_physics_test PRIVATE tt_physics)

# Only the research tools need the R5900 interpreter.
set(tt_ee "${GT3R_DIR}/tools/diffharness")
add_library(tt_interpreter STATIC "${CMAKE_CURRENT_LIST_DIR}/tt_ee.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/tt_race.cpp"
    "${tt_ee}/ee.cpp" "${tt_ee}/ee_mmi.cpp" "${tt_ee}/ee_fpu.cpp" "${tt_ee}/ee_vu0.cpp")
target_compile_features(tt_interpreter PUBLIC cxx_std_20)
target_include_directories(tt_interpreter PUBLIC "${tt_ee}" "${CMAKE_CURRENT_LIST_DIR}/../src")
target_link_libraries(tt_interpreter PUBLIC gt3r_engine PRIVATE ${CMAKE_DL_LIBS})

add_library(tt_checks STATIC "${CMAKE_CURRENT_LIST_DIR}/tt_rider.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/tt_doll.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/tt_seat.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/tt_collision.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/tt_driver.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/tt_timing.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/tt_recording.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/tt_object_checks.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/tt_motion.cpp")
target_link_libraries(tt_checks PUBLIC tt_interpreter tt_physics)

add_executable(ttdiff "${CMAKE_CURRENT_LIST_DIR}/diff.cpp")
target_link_libraries(ttdiff PRIVATE tt_checks)

add_executable(tttrace "${CMAKE_CURRENT_LIST_DIR}/trace.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/tt_cases.cpp")
target_link_libraries(tttrace PRIVATE tt_checks)

add_executable(ttsession "${CMAKE_CURRENT_LIST_DIR}/standalone.cpp" "${CMAKE_CURRENT_LIST_DIR}/tt_editor.cpp" "${CMAKE_CURRENT_LIST_DIR}/tt_course_audio.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/tt_sound_output.cpp" "${CMAKE_CURRENT_LIST_DIR}/tt_mix_checks.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/tt_stream_checks.cpp" "${CMAKE_CURRENT_LIST_DIR}/tt_wear_checks.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/tt_particle_checks.cpp" "${CMAKE_CURRENT_LIST_DIR}/tt_unit_checks.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/tt_demo.cpp" "${CMAKE_CURRENT_LIST_DIR}/tt_joint_checks.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/tt_camera_checks.cpp" "${CMAKE_CURRENT_LIST_DIR}/tt_director_checks.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/tt_meter_checks.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/tt_help_checks.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/tt_garage_checks.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/tt_series_checks.cpp" "${CMAKE_CURRENT_LIST_DIR}/tt_battle_checks.cpp")
target_link_libraries(ttsession PRIVATE tt_checks)

add_executable(ttfallcheck "${CMAKE_CURRENT_LIST_DIR}/rider_step.cpp")
target_link_libraries(ttfallcheck PRIVATE tt_checks)

add_executable(ttground "${CMAKE_CURRENT_LIST_DIR}/ground.cpp")
target_link_libraries(ttground PRIVATE tt_checks)

add_executable(ttsetup "${CMAKE_CURRENT_LIST_DIR}/setup.cpp")
target_link_libraries(ttsetup PRIVATE tt_physics tt_interpreter)

# The game consumes the R-Spec UI targets defined after this project hook.
set(tt_game_cmake "${CMAKE_CURRENT_LIST_DIR}/Game.cmake")
cmake_language(DEFER CALL include "${tt_game_cmake}")
add_executable(tt_ride_test "${CMAKE_CURRENT_LIST_DIR}/../tests/test_ride.cpp")
target_link_libraries(tt_ride_test PRIVATE tt_physics)
add_executable(tt_recovery_test "${CMAKE_CURRENT_LIST_DIR}/../tests/test_recovery.cpp")
target_link_libraries(tt_recovery_test PRIVATE tt_physics)
add_executable(tt_tour_test "${CMAKE_CURRENT_LIST_DIR}/../tests/test_tour.cpp")
target_link_libraries(tt_tour_test PRIVATE tt_physics)
add_executable(tt_audio_test "${CMAKE_CURRENT_LIST_DIR}/../tests/test_audio.cpp")
target_link_libraries(tt_audio_test PRIVATE tt_physics)
add_executable(tt_menu_test "${CMAKE_CURRENT_LIST_DIR}/../tests/test_menu.cpp")
target_link_libraries(tt_menu_test PRIVATE tt_physics)
add_executable(tt_device_test "${CMAKE_CURRENT_LIST_DIR}/../tests/test_device.cpp")
target_link_libraries(tt_device_test PRIVATE tt_physics)
