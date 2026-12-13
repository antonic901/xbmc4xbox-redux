/*
 *  Copyright (C) 2005-2018 Nikola Antonic
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "application/IApplicationComponent.h"
#include "storage/DetectDVDType.h"
#include "utils/Stopwatch.h"

#include "platform/xbox/threads/Idle.h"

class CCdgParser;
class CGUITextLayout;
class CFileItem;
class ILCD;

struct VOICE_MASK
{
  float energy;
  float pitch;
  float robotic;
  float whisper;
};

/*!
 * \brief Class handling application support for audio volume management.
 */
class CApplicationXbox : public IApplicationComponent
{
public:
  CApplicationXbox();

  void OnCreate();
  void OnInitialize();

  float GetCPUUsage();

  bool HasMemoryUpgrade() const;

  /*!
   \brief Checks if HDD spindown must be blocked

   Returns the true if spindown of HDD must be blocked.
   */
  bool MustBlockHDSpinDown(bool bCheckThisForNormalSpinDown = true);
  void CheckNetworkHDSpinDown(bool playbackStarted = false);
  void CheckHDSpindown();

  bool HasKaraoke() const { return m_pCdgParser != NULL; }
  bool IsKaraokeRunning();
  void StartKaraoke(const boost::shared_ptr<CFileItem>& pItem);
  void StopKaraoke();
  void ProcessKaraoke();
  VOICE_MASK GetKaraokeVoiceMask(int iPort) const { return m_karaokeVoiceMask[iPort]; }

  ILCD* GetLCD() const { return g_lcd; }
  bool HasLCD() const { return g_lcd != NULL; }
  void DimLCDOnPlayback(bool dim);
  void PrintXBETitleToLCD(const std::string& strXbePath);
  void SetLCDBacklight(int iValue);
  void UpdateLCD();

  bool Load(const TiXmlNode* settings);
  bool Save(TiXmlNode* settings) const;
  bool OnSettingChanged(const CSetting& setting);
  bool OnSettingAction(const CSetting& setting);

  void SetSpinDown(bool bSpinDown) { m_bSpinDown = bSpinDown; }
  void SetNetworkSpinDown(bool bNetworkSpinDown) { m_bNetworkSpinDown = bNetworkSpinDown; }

  /*!
   \brief Controls LED color of front panel.
   */
  void StartLEDControl(bool switchoff = false);

  /*!
   \brief Configure temperature, fan speed, initialize LCD, etc.
   */
  void StartServices();
  void StopServices();

  void CheckForUpdate();

private:
  MEDIA_DETECT::CDetectDVDMedia m_DetectDVDType;
  CIdleThread m_idleThread;

  bool m_hasMemoryUpgrade;

  bool m_bSpinDown;
  bool m_bNetworkSpinDown;
  unsigned int m_dwSpinDownTime;

  CCdgParser *m_pCdgParser;
  VOICE_MASK m_karaokeVoiceMask[4];

  ILCD *g_lcd;

  CGUITextLayout *m_debugLayout;

  CStopWatch m_updaterTimer;
};
