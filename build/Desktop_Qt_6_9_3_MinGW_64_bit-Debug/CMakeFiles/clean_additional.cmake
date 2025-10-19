# Additional clean files
cmake_minimum_required(VERSION 3.16)

if("${CONFIG}" STREQUAL "" OR "${CONFIG}" STREQUAL "Debug")
  file(REMOVE_RECURSE
  "CMakeFiles\\pt_chat_server_autogen.dir\\AutogenUsed.txt"
  "CMakeFiles\\pt_chat_server_autogen.dir\\ParseCache.txt"
  "CMakeFiles\\pt_chat_server_ui_autogen.dir\\AutogenUsed.txt"
  "CMakeFiles\\pt_chat_server_ui_autogen.dir\\ParseCache.txt"
  "CMakeFiles\\ptlogin_autogen.dir\\AutogenUsed.txt"
  "CMakeFiles\\ptlogin_autogen.dir\\ParseCache.txt"
  "CMakeFiles\\untitled2_autogen.dir\\AutogenUsed.txt"
  "CMakeFiles\\untitled2_autogen.dir\\ParseCache.txt"
  "pt_chat_server_autogen"
  "pt_chat_server_ui_autogen"
  "ptlogin_autogen"
  "untitled2_autogen"
  )
endif()
