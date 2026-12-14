/*
 *  Copyright (C) 2005-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "ThumbLoader.h"

class CPictureThumbLoader : public CThumbLoader
{
public:
  CPictureThumbLoader();
  virtual ~CPictureThumbLoader();

  virtual bool LoadItem(CFileItem* pItem);
  virtual bool LoadItemCached(CFileItem* pItem);
  virtual bool LoadItemLookup(CFileItem* pItem);
  void SetRegenerateThumbs(bool regenerate) { m_regenerateThumbs = regenerate; }
  static void ProcessFoldersAndArchives(CFileItem *pItem);

protected:
  virtual void OnLoaderFinish();

private:
  bool m_regenerateThumbs;
};
