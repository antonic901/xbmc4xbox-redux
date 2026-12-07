/*
 *  Copyright (C) 2023-2025
 *  This file is part of XBMC - https://github.com/antonic901/xbmc4xbox-redux
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE.md for more information.
 */

#pragma once

#include "guilib/GUIDialog.h"

class CFileItem;
class CFileItemList;

class CGUIDialogProgramInfo :
      public CGUIDialog
{
public:
  CGUIDialogProgramInfo(void);
  virtual ~CGUIDialogProgramInfo(void);
  bool OnMessage(CGUIMessage& message);

  virtual boost::shared_ptr<CFileItem> GetCurrentListItem(int offset = 0) { return m_programItem; }
  virtual bool HasListItems() const { return true; }

  static void ShowFor(const boost::shared_ptr<CFileItem>& item);

protected:
  void OnInitWindow();

  void SetProgram(const boost::shared_ptr<CFileItem>& item);

  void Update();
  void SetLabel(int iControl, const std::string& strLabel);

  // link screenshot to games
  void ClearScreenshotList();

  void PlayTrailer();

  boost::shared_ptr<CFileItem> m_programItem;
  CFileItemList *m_screenshotList;
};
