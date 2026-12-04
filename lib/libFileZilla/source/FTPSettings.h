/*
 *  Copyright (C) 2023-2026 Team Xodi
 *  This file is part of Xodi - https://xodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "ServiceBroker.h"
#include "settings/AdvancedSettings.h"
#include "settings/Settings.h"
#include "settings/SettingsComponent.h"

namespace FTPSettings
{
inline bool AutoFATX()
{
  const boost::shared_ptr<CSettingsComponent> component = CServiceBroker::GetSettingsComponent();
  return component && component->GetSettings()->GetBool("services.ftpautofatx");
}

inline bool ShowCacheDrives()
{
  const boost::shared_ptr<CSettingsComponent> component = CServiceBroker::GetSettingsComponent();
  return component && component->GetAdvancedSettings()->m_FTPShowCache;
}
}
