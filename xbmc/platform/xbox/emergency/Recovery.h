/*
 *  Copyright (C) 2023-2026 Team Xodi
 *  This file is part of Xodi - https://xodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include <xtl.h>
#include <xfont.h>

#include <string>

class CXBFileZilla;

class CRecovery
{
public:
  CRecovery();
  ~CRecovery();

  /*! \brief Read the Xbox launch data at startup to check for an recovery request.

   \return True if the title launch data contains the marker set by Launch().
   */
  static bool IsRequested();

  /*! \brief Relaunch the current XBE with the recovery marker set after startup fails.

   A successful launch transfers control to the new image. If drive mapping or launch
   fails, this method waits one second and retries until the launch succeeds.
   */
  static void Launch();

  static bool IsEthernetConnected();
  static bool StartDHCP();

  static void Start();

private:
  void StartRecovery();

  void InitBasicD3D();
  void ShowStatus(const std::wstring& status);

  std::string GetIPAddress() const;
  std::string WaitForConnection() const;

  bool ConfigureFTPUser(CXBFileZilla& server);
  void ServeFTP(std::string ip);

  LPDIRECT3D8 m_pD3D;
  LPDIRECT3DDEVICE8 m_pd3dDevice;
  XFONT* m_font;
};
