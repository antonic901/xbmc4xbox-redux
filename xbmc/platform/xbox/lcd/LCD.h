#pragma once

/*
 *      Copyright (C) 2005-2013 Team XBMC
 *      http://xbmc.org
 *
 *  This Program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2, or (at your option)
 *  any later version.
 *
 *  This Program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with XBMC; see the file COPYING.  If not, see
 *  <http://www.gnu.org/licenses/>.
 *
 */

#include "threads/Thread.h"

#include "guilib/GUILabelControl.h"  // for CInfoPortion

#include <string>
#include <vector>

class TiXmlNode;

#define MAX_ROWS 20

enum LCD_TYPE
{
  LCD_TYPE_NONE = 0,
  LCD_TYPE_LCD_HD44780 = 1,
  LCD_TYPE_LCD_KS0073 = 2,
  LCD_TYPE_VFD = 3
};

enum LCD_MODCHIP
{
  MODCHIP_SMARTXX = 0,
  MODCHIP_XENIUM = 1,
  MODCHIP_XECUTER3 = 2,
  MODCHIP_MODXO_HD44780 = 3,
  MODCHIP_MODXO_LCDXXXX = 4,
  MODCHIP_MODXO_SPI2PAR = 5,
  MODCHIP_ALADDIN_SPI2PAR = 6,
  MODCHIP_SMBUS_HD44780 = 7
};

class ILCD : public CThread
{
public:
  enum LCD_MODE {
                        LCD_MODE_GENERAL = 0,
                        LCD_MODE_MUSIC,
                        LCD_MODE_VIDEO,
                        LCD_MODE_NAVIGATION,
                        LCD_MODE_SCREENSAVER,
                        LCD_MODE_XBE_LAUNCH,
                        LCD_MODE_MAX
                };
  enum CUSTOM_CHARSET {
                        CUSTOM_CHARSET_DEFAULT = 0,
                        CUSTOM_CHARSET_SMALLCHAR,
                        CUSTOM_CHARSET_MEDIUMCHAR,
                        CUSTOM_CHARSET_BIGCHAR,
                        CUSTOM_CHARSET_MAX
                };
  virtual void Initialize();
  virtual void Stop() = 0;
  virtual void SetBackLight(int iLight) = 0;
  virtual void SetContrast(int iContrast) = 0;
  virtual void SetLine(int iLine, const std::string& strLine) = 0;
  std::string GetProgressBar(double tCurrent, double tTotal);
  void SetCharset( UINT nCharset );
  std::string GetBigDigit( UINT _nCharset, int _nDigit, UINT _nLine, UINT _nMinSize, UINT _nMaxSize, bool _bSpacePadding );
  void LoadSkin(const std::string &xmlFile);
  void Reset();
  void Render(LCD_MODE mode);
  ILCD() : CThread("ILCD") {}
protected:
  virtual void Process() = 0;
  void StringToLCDCharSet(std::string& strText);
  unsigned char GetLCDCharsetCharacter( UINT _nCharacter, int _nCharset=-1);
  void LoadMode(TiXmlNode *node, LCD_MODE mode);
private:
  std::vector<KODI::GUILIB::GUIINFO::CGUIInfoLabel> m_lcdMode[LCD_MODE_MAX];
  UINT m_eCurrentCharset;
};
