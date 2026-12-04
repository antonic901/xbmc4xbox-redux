/*
 *  Copyright (C) 2023-2026 Team Xodi
 *  This file is part of Xodi - https://xodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "Recovery.h"

#include "libFileZilla/XBFileZilla.h"
#include "platform/xbox/Undocumented.h"
#include "platform/xbox/storage/IoSupport.h"
#include "utils/StringUtils.h"
#include "utils/log.h"

namespace
{
const unsigned int dhcpTimeoutMs = 60000;
const char recoveryLaunchData[] = "Xodi.Recovery.1";
}

CRecovery::CRecovery() : m_pD3D(NULL), m_pd3dDevice(NULL), m_font(NULL)
{
}

CRecovery::~CRecovery()
{
  if (m_font)
    m_font->Release();
  if (m_pd3dDevice)
    m_pd3dDevice->Release();
  if (m_pD3D)
    m_pD3D->Release();
}

bool CRecovery::IsRequested()
{
  DWORD type;
  LAUNCH_DATA data;
  return XGetLaunchInfo(&type, &data) == ERROR_SUCCESS && type == LDT_TITLE &&
         memcmp(data.Data, recoveryLaunchData, sizeof(recoveryLaunchData)) == 0;
}

void CRecovery::Launch()
{
  char szRoot[MAX_PATH];
  memcpy(szRoot, XeImageFileName->Buffer + 8, XeImageFileName->Length - 8);
  szRoot[XeImageFileName->Length - 8] = '\0';

  const char* szFileName = strrchr(szRoot, '\\');

  char szPath[MAX_PATH], szXbe[MAX_PATH];
  _snprintf(szPath, sizeof(szPath), "%.*s", (int)(szFileName - szRoot), szRoot);
  _snprintf(szXbe, sizeof(szXbe), "d:\\%s", szFileName + 1);

  LAUNCH_DATA data = {};
  memcpy(data.Data, recoveryLaunchData, sizeof(recoveryLaunchData));
  while(true)
  {
    if (SUCCEEDED(CIoSupport::RemapDriveLetter("D", szPath)))
    {
      DWORD error = XLaunchNewImage(szXbe, &data);
      CLog::Log(LOGERROR, "Unable to launch recovery (error %lu)", error);
    }
    Sleep(1000);
  }
}

void CRecovery::InitBasicD3D()
{
  m_pD3D = Direct3DCreate8(D3D_SDK_VERSION);
  if (!m_pD3D)
    return;

  D3DPRESENT_PARAMETERS params = {};
  params.BackBufferWidth = 720;
  params.BackBufferHeight = XGetVideoStandard() == XC_VIDEO_STANDARD_PAL_I ? 576 : 480;
  params.BackBufferFormat = D3DFMT_LIN_X8R8G8B8;
  params.BackBufferCount = 1;
  params.SwapEffect = D3DSWAPEFFECT_COPY;
  params.FullScreen_PresentationInterval = D3DPRESENT_INTERVAL_IMMEDIATE;

  if (SUCCEEDED(m_pD3D->CreateDevice(0, D3DDEVTYPE_HAL, NULL, D3DCREATE_HARDWARE_VERTEXPROCESSING,
                                     &params, &m_pd3dDevice)))
    XFONT_OpenDefaultFont(&m_font);
}

void CRecovery::ShowStatus(const std::wstring& status)
{
  if (!m_pd3dDevice || !m_font)
    return;

  LPDIRECT3DSURFACE8 buffer = NULL;
  if (FAILED(m_pd3dDevice->GetBackBuffer(0, D3DBACKBUFFER_TYPE_MONO, &buffer)))
    return;

  m_pd3dDevice->Clear(0, NULL, D3DCLEAR_TARGET, 0, 0, 0);
  m_font->SetTextColor(D3DCOLOR_XRGB(255, 64, 64));
  m_font->TextOut(buffer, L"Xodi emergency recovery", -1, 64, 56);
  m_font->SetTextColor(D3DCOLOR_XRGB(255, 255, 255));
  m_font->TextOut(buffer, status.c_str(), -1, 64, 108);
  buffer->Release();
  m_pd3dDevice->Present(NULL, NULL, NULL, NULL);
}

bool CRecovery::IsEthernetConnected()
{
  return (XNetGetEthernetLinkStatus() & XNET_ETHERNET_LINK_ACTIVE) != 0;
}

bool CRecovery::StartDHCP()
{
  TXNetConfigParams config = {};
  XNetLoadConfigParams(&config);
  config.Flag = 0; // Obtain the IP address and DNS servers via DHCP.

  XNetStartupParams params = {};
  params.cfgSizeOfStruct = sizeof(params);
  params.cfgFlags = XNET_STARTUP_BYPASS_SECURITY;
  if (XNetStartup(&params) != 0)
    return false;

  WSADATA wsaData;
  if (XNetConfig(&config, 0) != 0 || WSAStartup(MAKEWORD(2, 2), &wsaData) != 0)
  {
    XNetCleanup();
    return false;
  }
  return true;
}

std::string CRecovery::GetIPAddress() const
{
  XNADDR address = {};
  DWORD state = XNetGetTitleXnAddr(&address);
  if (!(state & XNET_GET_XNADDR_DHCP) ||
      (state & (XNET_GET_XNADDR_NONE | XNET_GET_XNADDR_TROUBLESHOOT)) || !address.ina.s_addr)
    return "";

  const BYTE* octets = reinterpret_cast<const BYTE*>(&address.ina);
  return StringUtils::Format("%u.%u.%u.%u", octets[0], octets[1], octets[2], octets[3]);
}

std::string CRecovery::WaitForConnection() const
{
  unsigned int started = GetTickCount();
  while (IsEthernetConnected())
  {
    std::string ip = GetIPAddress();
    if (!ip.empty() || GetTickCount() - started >= dhcpTimeoutMs)
      return ip;
    Sleep(250);
  }
  return "";
}

bool CRecovery::ConfigureFTPUser(CXBFileZilla& server)
{
  server.mSettings.SetMaxUsers(0);
  server.mSettings.SetWelcomeMessage("Xodi emergency recovery console FTP.");
  server.RemoveUser("xbox");

  CXFUser* user = NULL;
  server.AddUser("xbox", user);

  user->SetPassword("xbox");
  user->SetShortcutsEnabled(false);
  user->SetUseRelativePaths(false);
  user->SetBypassUserLimit(false);
  user->SetUserLimit(0);
  user->SetIPLimit(0);
  const DWORD read = XBFILE_READ | XBDIR_LIST | XBDIR_SUBDIRS;
  const DWORD write = read | XBFILE_WRITE | XBFILE_DELETE | XBFILE_APPEND | XBDIR_DELETE | XBDIR_CREATE;
  user->AddDirectory("/", write | XBDIR_HOME);
  user->AddDirectory("C:\\", write);
  user->AddDirectory("D:\\", read);
  user->AddDirectory("E:\\", write);
  user->AddDirectory("Q:\\", write);
  for (const char* letter = "FGRSVWAB"; *letter; ++letter)
  {
    char drive[] = "F:\\";
    drive[0] = *letter;
    const char name[] = {*letter, 0};
    if (CIoSupport::DriveExists(name))
      user->AddDirectory(drive, write);
  }
  user->CommitChanges();
  delete user;
  return true;
}

void CRecovery::ServeFTP(std::string ip)
{
  CXBFileZilla server(NULL);
  if (server.Start())
  {
    if (ConfigureFTPUser(server))
    {
      int port = server.mSettings.GetServerPort();
      std::string displayedIP;
      while (!ip.empty() && IsEthernetConnected())
      {
        if (displayedIP != ip)
        {
          ShowStatus(StringUtils::Format(L"FTP: %S:%d   Login: xbox/xbox", ip.c_str(), port));
          displayedIP = ip;
        }
        Sleep(250);
        ip = GetIPAddress();
      }
      server.Stop();
      return;
    }
    server.Stop();
  }
  ShowStatus(L"Unable to start FTP. Retrying...");
  Sleep(2000);
}

void CRecovery::StartRecovery()
{
  InitBasicD3D();
  while(true)
  {
    if (!IsEthernetConnected())
    {
      ShowStatus(L"Connect a LAN cable.");
      while (!IsEthernetConnected())
        Sleep(250);
    }

    ShowStatus(L"Waiting for a DHCP address...");
    if (StartDHCP())
    {
      std::string ip = WaitForConnection();
      if (!ip.empty())
        ServeFTP(ip);
      WSACleanup();
      XNetCleanup();
    }
    Sleep(250);
  }
}

void CRecovery::Start()
{
  CRecovery recovery;
  recovery.StartRecovery();
}
