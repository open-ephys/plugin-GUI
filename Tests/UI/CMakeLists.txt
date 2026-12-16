
include(../ComponentRules.cmake)
add_sources(${COMPONENT_NAME}_tests
		CPUMeterTests.cpp
		DataViewportTests.cpp
		PluginInstallerTests.cpp
)
target_include_directories(
		${COMPONENT_NAME}_tests
		PRIVATE
		"${SOURCE_DIRECTORY}"
)
