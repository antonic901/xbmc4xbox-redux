/*
 *  Copyright (C) 2005-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "OpticalBuiltins.h"

#include "ServiceBroker.h"

#ifdef HAS_OPTICAL_DRIVE
#include "storage/MediaManager.h"
#include "storage/IoSupport.h"
#endif

#ifdef HAS_CDDA_RIPPER
#include "cdrip/CDDARipper.h"
#endif

/*! \brief Eject the tray of an optical drive.
 *  \param params (ignored)
 */
static int Eject(const std::vector<std::string>& params)
{
#ifdef HAS_OPTICAL_DRIVE
  CIoSupport::ToggleTray();
#endif

  return 0;
}

/*! \brief Detach the virtual ISO.
 *  \param params (ignored)
 */
static int DetachISO(const std::vector<std::string>& params)
{
#ifdef HAS_OPTICAL_DRIVE
  CIoSupport::DetachVirtualCDROM();
#endif

  return 0;
}

/*! \brief Rip currently inserted CD.
 *  \param params (ignored)
 */
static int RipCD(const std::vector<std::string>& params)
{
#ifdef HAS_CDDA_RIPPER
  KODI::CDRIP::CCDDARipper::GetInstance().RipCD();
#endif

  return 0;
}

// Note: For new Texts with comma add a "\" before!!! Is used for table text.
//
/// \page page_List_of_built_in_functions
/// \section built_in_functions_9 Optical container built-in's
///
/// -----------------------------------------------------------------------------
///
/// \table_start
///   \table_h2_l{
///     Function,
///     Description }
///   \table_row2_l{
///     <b>`DetachISO`</b>
///     ,
///     Detaches the ISO mounted on the virtual CD-ROM drive.
///   }
///   \table_row2_l{
///     <b>`EjectTray`</b>
///     ,
///     Either opens or closes the DVD tray\, depending on its current state.
///   }
///   \table_row2_l{
///     <b>`RipCD`</b>
///     ,
///     Will rip the inserted CD from the DVD-ROM drive.
///   }
/// \table_end
///

CBuiltins::CommandMap COpticalBuiltins::GetOperations() const
{
  CBuiltins::CommandMap commands;

  CBuiltins::BUILT_IN builtin1 = {"Close or open the DVD tray", 0, Eject};
  commands.insert(std::make_pair("ejecttray", builtin1));

  CBuiltins::BUILT_IN builtin2 = {"Rip the currently inserted audio CD", 0, RipCD};
  commands.insert(std::make_pair("ripcd", builtin2));

  CBuiltins::BUILT_IN builtin3 = {"Detach the virtual ISO", 0, DetachISO};
  commands.insert(std::make_pair("detachiso", builtin3));

  return commands;
}
