cmake_minimum_required(VERSION 3.0.0 FATAL_ERROR)

get_filename_component(RXDK_SAMPLE_COMMON "${RXDK_CLI}/../../samples/RxdkSamples/Common" ABSOLUTE)

add_library(filezilla STATIC
  ${RXDK_SAMPLE_COMMON}/Src/xbinput.cpp
  XBFileZilla.cpp
  XBFileZillaImp.cpp
  bsdsfv.cpp
  source/Accounts.cpp
  source/AdminInterface.cpp
  source/AdminListenSocket.cpp
  source/AdminSocket.cpp
  source/AsyncSocketEx.cpp
  source/ControlSocket.cpp
  source/ExternalIpCheck.cpp
  source/FileLogger.cpp
  source/ListenSocket.cpp
  source/MFC64bitFix.cpp
  source/Options.cpp
  source/Permissions.cpp
  source/Server.cpp
  source/ServerThread.cpp
  source/SpeedLimit.cpp
  source/StdAfx.cpp
  source/Thread.cpp
  source/TransferSocket.cpp
  source/misc/MarkupSTL.cpp
  source/misc/md5.cpp
  source/version.cpp
  windows.cpp
  xbnetwork.cpp
  xbserver.cpp
  xbtimer.cpp
  xbwindows.cpp
)
target_compile_definitions(filezilla PRIVATE
  NOLAYERS
)
target_include_directories(filezilla PRIVATE
  .
  source
  modified
  ${RXDK_SAMPLE_COMMON}/Include
  ..
  ../boost
  ../tinyxml
  ../../xbmc
  ../../xbmc/platform/xbox
)
