/*
 *  Copyright (C) 2023-2026 Team Xodi
 *  This file is part of Xodi - https://xodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "guilib/GUIWindow.h"

#define CONTROL_GAMES_LIST  5000

class CGUIWindowInsignia : public CGUIWindow
{
public:
  CGUIWindowInsignia(void);
  virtual ~CGUIWindowInsignia(void);
  virtual bool OnMessage(CGUIMessage& message);
  virtual bool OnAction(const CAction &action);

protected:
  virtual void OnInitWindow();

private:
  void SetProperties();
};
