/*
 *  Copyright (C) 2005-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include <vector>

#include <boost/shared_ptr.hpp>

class CSetting;
class ILCD;
enum LCD_MODCHIP;
struct IntegerSettingOption;

class CLCDFactory
{
public:
  static ILCD* Create(const LCD_MODCHIP& type);

  static void SettingOptionsI2CAddressesFiller(const boost::shared_ptr<const CSetting>& setting,
                                               std::vector<IntegerSettingOption>& list,
                                               int& current,
                                               void* data);
};

