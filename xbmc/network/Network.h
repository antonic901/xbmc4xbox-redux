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

#include "threads/CriticalSection.h"

#include <string>

// Time to wait before we give up on network init
#define WAIT_TIME 10000

enum NetworkConfigurations
{
  NETWORK_DASH = 0,
  NETWORK_DHCP,
  NETWORK_STATIC,
  NETWORK_INSIGNIA,
};

struct network_info
{
  char ip[32];
  char gateway[32];
  char subnet[32];
  char DNS1[32];
  char DNS2[32];
  bool DHCP;
  char dhcpserver[32];
};

class CNetworkServices;

class CNetwork
{
public:

  enum EMESSAGE
  {
    SERVICES_UP,
    SERVICES_DOWN
  };

  CNetwork(void);
  ~CNetwork(void);

  // Get network services
  CNetworkServices& GetServices() { return *m_services; }

  /* initializes network settings */
  bool Initialize(int iAssignment, const char* szLocalAddress, const char* szLocalSubnet, const char* szLocalGateway, const char* szNameServer, const char* szNameServerAlt);
  void Deinitialize();

  /* waits for network to finish init */
  bool WaitForSetup(unsigned int iTimeout = WAIT_TIME);

  // Return true if the magic packet was send
  bool WakeOnLan(char *mac);

  bool CheckNetwork(int count);
  bool SetupNetwork();
  bool IsEthernetConnected();
  bool IsConnected() { return IsEthernetConnected(); };
  bool IsAvailable(bool wait = false);
  bool IsInited() { return m_inited; }

  /* updates and returns current network state */
  /* will return pending if network is not up and running */
  /* should really be called once in a while should network */
  /* be unplugged */
  DWORD UpdateState();
  void LogState();

  /* callback from application controlled thread to handle any setup */
  void NetworkMessage(EMESSAGE message, DWORD dwParam);

  struct network_info m_networkinfo;

   // Return true if given name or ip address corresponds to localhost
   bool IsLocalHost(const std::string& hostname);

  // Waits for the first network interface to become available
  void WaitForNet();

protected:
  bool  m_networkup;  /* true if network is available */
  bool  m_inited;     /* true if initalized() has been called */
  DWORD m_laststate;  /* will hold the last state, to notice changes */
  DWORD m_lastlink;   /* will hold the last link, to notice changes */
private:
  void NetworkDown();
  void NetworkUp();
  CCriticalSection  m_critSection;

  CNetworkServices* m_services;
};
