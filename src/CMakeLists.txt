add_executable(oces_viewer oces_viewer.cpp)
target_sources(oces_viewer
  PUBLIC FILE_SET CXX_MODULES BASE_DIRS ${PROJECT_SOURCE_DIR}
  FILES ${OCES_VIEWER_MODULES}
)
target_include_directories(oces_viewer AFTER PRIVATE
  ${HDF5_INCLUDE_DIR} ${OPENGL_INCLUDE_DIR} ${GLFW3_INCLUDE_DIR} ${FREETYPE_INCLUDE_DIRS}
  ${PROJECT_SOURCE_DIR}/extern
  ${PROJECT_SOURCE_DIR}/extern/mathplot
)
target_link_libraries(oces_viewer OpenGL::GL Freetype::Freetype glfw glad ${HDF5_LIBRARIES} mplot_fontdata)

# OCES format to compound-ray format (text output)
add_executable(oces2cray oces2cray.cpp)
target_sources(oces2cray
  PUBLIC FILE_SET CXX_MODULES BASE_DIRS ${PROJECT_SOURCE_DIR}
  FILES ${OCES_READER_MODULES} ${OCES_WRITER_MODULES}
)
target_include_directories(oces2cray AFTER PRIVATE
  ${HDF5_INCLUDE_DIR}
  ${PROJECT_SOURCE_DIR}/extern
)
target_link_libraries(oces2cray ${HDF5_LIBRARIES})

# OCES format to CSV files
add_executable(oces2csv oces2csv.cpp)
target_sources(oces2csv
  PUBLIC FILE_SET CXX_MODULES BASE_DIRS ${PROJECT_SOURCE_DIR}
  FILES ${OCES_READER_MODULES} ${OCES_WRITER_MODULES}
)
target_include_directories(oces2csv AFTER PRIVATE ${HDF5_INCLUDE_DIR} ${PROJECT_SOURCE_DIR}/extern)
target_link_libraries(oces2csv ${HDF5_LIBRARIES})

# CSV files to OCES format
add_executable(csv2oces csv2oces.cpp)
target_sources(csv2oces
  PUBLIC FILE_SET CXX_MODULES BASE_DIRS ${PROJECT_SOURCE_DIR}
  FILES ${OCES_READER_MODULES} ${OCES_WRITER_MODULES}
)
target_include_directories(csv2oces AFTER PRIVATE ${HDF5_INCLUDE_DIR} ${PROJECT_SOURCE_DIR}/extern)
target_link_libraries(csv2oces ${HDF5_LIBRARIES})
