/*
 *  Copyright (C) 2023-2026 Team Xodi
 *  This file is part of Xodi - https://xodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "InsigniaManager.h"

class CInsigniaJob : public CJob
{
public:
  virtual bool DoWork();

  const CInsigniaInfo &GetInfo() const;

private:
  CInsigniaInfo m_info;
};
