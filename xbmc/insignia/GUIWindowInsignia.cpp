/*
 *  Copyright (C) 2023-2026 Team Xodi
 *  This file is part of Xodi - https://xodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "GUIWindowInsignia.h"

#include "GUIUserMessages.h"
#include "InsigniaManager.h"
#include "ServiceBroker.h"
#include "dialogs/GUIDialogKaiToast.h"
#include "guilib/GUIBaseContainer.h"
#include "guilib/GUIListItem.h"
#include "guilib/GUIStaticItem.h"
#include "guilib/LocalizeStrings.h"
#include "guilib/WindowIDs.h"
#include "guilib/listproviders/StaticProvider.h"
#include "input/actions/Action.h"
#include "input/keyboard/KeyIDs.h"
#include "programs/ProgramDatabase.h"
#include "programs/launchers/ProgramLauncher.h"
#include "utils/Variant.h"

CGUIWindowInsignia::CGUIWindowInsignia(void)
    : CGUIWindow(WINDOW_INSIGNIA, "Insignia.xml")
{
  m_loadType = KEEP_IN_MEMORY;
}

CGUIWindowInsignia::~CGUIWindowInsignia(void)
{}

bool CGUIWindowInsignia::OnMessage(CGUIMessage& message)
{
  switch ( message.GetMessage() )
  {
  case GUI_MSG_NOTIFY_ALL:
    if (message.GetParam1() == GUI_MSG_WINDOW_RESET)
    {
      CServiceBroker::GetInsigniaManager().Reset();
      SetProperties();
      return true;
    }
    else if (message.GetParam1() == GUI_MSG_INSIGNIA_FETCHED)
    {
      SetProperties();
    }
    break;
  default:
    break;
  }

  return CGUIWindow::OnMessage(message);
}

bool CGUIWindowInsignia::OnAction(const CAction &action)
{
  CGUIControl *focusedControl = GetFocusedControl();
  if (focusedControl && focusedControl->IsContainer() && action.GetButtonCode() == KEY_BUTTON_A && focusedControl->GetID() == CONTROL_GAMES_LIST)
  {
    boost::shared_ptr<CGUIListItem> game = static_cast<CGUIBaseContainer*>(focusedControl)->GetListItem(0);
    if (!game)
      return false;

    CProgramDatabase database;
    database.Open();

    std::string gamePath = database.GetXBEPathByTitleId(game->GetProperty("code").asString());
    if (gamePath.empty())
      CGUIDialogKaiToast::QueueNotification(CGUIDialogKaiToast::Info, "Insignia", g_localizeStrings.Get(38903));
    else
      LAUNCHERS::CProgramLauncher::LaunchProgram(gamePath);

    return true;
  }

  return CGUIWindow::OnAction(action);
}

void CGUIWindowInsignia::OnInitWindow()
{
  CGUIWindow::OnInitWindow();
  CServiceBroker::GetInsigniaManager().IsFetched();
  SetProperties();
}

void CGUIWindowInsignia::SetProperties()
{
  const CInsigniaInfo info = CServiceBroker::GetInsigniaManager().GetSnapshot();
  SetProperty("LastTimeUpdated", info.lastUpdateTime);
  SetProperty("GamesSupported", info.games_supported);
  SetProperty("RegisteredUsers", info.registered_users);
  SetProperty("OnlineUsers", info.users_online_now);

  CGUIControl* control = GetControl(CONTROL_GAMES_LIST);
  if (!control || !control->IsContainer())
    return;

  std::vector<CGUIStaticItemPtr> items;
  for (std::vector<game_info>::const_iterator it = info.m_games.begin(); it != info.m_games.end(); ++it)
  {
    CFileItemPtr item(new CFileItem(it->name));
    item->SetArt("icon", it->thumbnail);
    item->SetProperty("code", it->code);
    item->SetProperty("name", it->name);
    item->SetProperty("serial", it->serial);
    item->SetProperty("url", it->url);
    item->SetProperty("last_active_sessions", it->last_active_sessions);
    item->SetProperty("last_active_users", it->last_active_users);
    item->SetProperty("active_users", it->active_users);
    item->SetProperty("active_sessions", it->active_sessions);
    item->SetProperty("online_users", it->online_users);
    item->SetProperty("has_live_aware_feature", it->has_live_aware_feature);
    item->SetProperty("has_matchmaking_feature", it->has_matchmaking_feature);
    item->SetProperty("has_leaderboards_feature", it->has_leaderboards_feature);
    item->SetProperty("has_user_generated_content_feature", it->has_user_generated_content_feature);
    CGUIStaticItemPtr staticItem(new CGUIStaticItem(*item));
    items.push_back(staticItem);
  }

  boost::shared_ptr<IListProvider> provider(new CStaticListProvider(items));
  static_cast<CGUIBaseContainer*>(control)->SetListProvider(provider);
  if (!items.empty() && GetFocusedControlID() != CONTROL_GAMES_LIST)
    SET_CONTROL_FOCUS(CONTROL_GAMES_LIST, 0);
}
