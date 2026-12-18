#pragma once

#include "platform/xbox/lcd/LCD.h"
#include "threads/Thread.h"

#include <string>

#define MAX_ROWS 20

class CModxoLCDHD44780 : public ILCD
{
public:
  CModxoLCDHD44780();
  virtual ~CModxoLCDHD44780(void);
  virtual void Initialize();
  virtual void Stop();
  virtual void SetBackLight(int iLight);
  virtual void SetContrast(int iContrast);
protected:
  virtual void Process();
  virtual void SetLine(int iLine, const std::string& strLine);
  void    DisplayInit();
  void    DisplaySetBacklight(unsigned char level);
  void    DisplaySetContrast(unsigned char level);
  void    DisplayProgressBar(unsigned char percent, unsigned char charcnt);
  void    DisplayClearChars(unsigned char startpos , unsigned char line, unsigned char lenght) ;
  void    DisplayWriteString(char *pointer) ;
  void    DisplayWriteFixtext(const char *textstring);
  void    DisplaySetPos(unsigned char pos, unsigned char line) ;
  void    DisplayBuildCustomChars() ;
  void    wait_us(unsigned int value) ;
  unsigned int m_iColumns;  // display columns for each line
  unsigned int m_iRows;  // total number of rows
  unsigned int m_iActualpos;  // actual cursor possition
  int          m_iBackLight;
  int          m_iContrast;
  int          m_iI2CAddress;
  bool         m_bUpdate[MAX_ROWS];
  std::string   m_strLine[MAX_ROWS];
  int          m_iPos[MAX_ROWS];
  DWORD        m_dwSleep[MAX_ROWS];
  CEvent       m_event;
};
