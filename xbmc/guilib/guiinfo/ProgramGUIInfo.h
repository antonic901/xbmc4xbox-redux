/*
 *  Copyright (C) 2023-2026 Team Xodi
 *  This file is part of Xodi - https://xodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "guilib/guiinfo/GUIInfoProvider.h"

namespace KODI
{
namespace GUILIB
{
namespace GUIINFO
{

class CProgramGUIInfo : public CGUIInfoProvider
{
public:
  virtual bool InitCurrentItem(CFileItem*) { return false; }
  virtual bool GetLabel(std::string& value, const CFileItem *item, int contextWindow, const CGUIInfo &info, std::string *fallback) const;
  virtual bool GetInt(int&, const CGUIListItem*, int, const CGUIInfo&) const { return false; }
  virtual bool GetBool(bool&, const CGUIListItem*, int, const CGUIInfo&) const { return false; }
};

} // namespace GUIINFO
} // namespace GUILIB
} // namespace KODI
