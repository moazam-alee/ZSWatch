FILE(GLOB app_sources CONFIGURE_DEPENDS *.c)
target_sources(app PRIVATE ${app_sources})