/*
 *  Copyright (C) 2005-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "system.h"
#include "LCDFactory.h"

#include "Aladdin/AladdinLCDSPI2PAR.h"
#include "LCD.h"
#include "Modxo/ModxoLCDHD44780.h"
#include "Modxo/ModxoLCDSPI2PAR.h"
#include "Modxo/ModxoLCDXXXX.h"
#include "SMBUS/SMBUSLCDHD44780.h"
#include "libXenium/XeniumLCD.h"
#include "settings/lib/Setting.h"
#include "smartXX/smartxxlcd.h"
#include "utils/StringUtils.h"
#include "x3lcd/x3lcd.h"

ILCD* CLCDFactory::Create(const LCD_MODCHIP& type)
{
  if (type == MODCHIP_XENIUM)
    return new CXeniumLCD();
  if (type == MODCHIP_SMARTXX)
    return new CSmartXXLCD();
  if (type == MODCHIP_XECUTER3)
    return new CX3LCD();
  if (type == MODCHIP_MODXO_HD44780)
    return new CModxoLCDHD44780();
  if (type == MODCHIP_MODXO_LCDXXXX)
    return new CModxoLCDXXXX();
  if (type == MODCHIP_MODXO_SPI2PAR)
    return new CModxoLCDSPI2PAR();
  if (type == MODCHIP_ALADDIN_SPI2PAR)
    return new CAladdinLCDSPI2PAR();
  if (type == MODCHIP_SMBUS_HD44780)
    return new CSMBUSLCDHD44780();

  return NULL;
}

void CLCDFactory::SettingOptionsI2CAddressesFiller(const boost::shared_ptr<const CSetting>& setting,
                                                   std::vector<IntegerSettingOption>& list,
                                                   int& current,
                                                   void* data)
{
  // addresses used by the I2C display controllers and expanders
  for (int i = 0x20; i <= 0x27; ++i)
    list.push_back(IntegerSettingOption(StringUtils::Format("0x%02x", i), i));
  for (int i = 0x38; i <= 0x3f; ++i)
    list.push_back(IntegerSettingOption(StringUtils::Format("0x%02x", i), i));
}
