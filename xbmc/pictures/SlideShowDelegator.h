/*
 *  Copyright (C) 2023 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "interfaces/ISlideShowDelegate.h"

#include <boost/shared_ptr.hpp>
#include <string>
#include <vector>

class CSlideShowDelegator : public ISlideShowDelegate
{
public:
  CSlideShowDelegator() {}
  virtual ~CSlideShowDelegator() {}

  void SetDelegate(ISlideShowDelegate* delegate);
  void ResetDelegate();

  // Implementation of ISlideShowDelegate
  virtual void Add(const CFileItem* picture);
  virtual bool IsPlaying() const;
  virtual void Select(const std::string& picture);
  virtual void GetSlideShowContents(CFileItemList& list);
  virtual boost::shared_ptr<const CFileItem> GetCurrentSlide();
  virtual void StartSlideShow();
  virtual void PlayPicture();
  virtual bool InSlideShow() const;
  virtual int NumSlides() const;
  virtual int CurrentSlide() const;
  virtual bool IsPaused() const;
  virtual bool IsShuffled() const;
  virtual void Reset();
  virtual void Shuffle();
  virtual int GetDirection() const;
  virtual void RunSlideShow(const std::string& strPath,
                            bool bRecursive = false,
                            bool bRandom = false,
                            bool bNotRandom = false,
                            const std::string& beginSlidePath = "",
                            bool startSlideShow = true,
                            SortBy method = SortByLabel,
                            SortOrder order = SortOrderAscending,
                            SortAttribute sortAttributes = SortAttributeNone,
                            const std::string& strExtensions = "");
  virtual void AddFromPath(const std::string& strPath,
                           bool bRecursive,
                           SortBy method = SortByLabel,
                           SortOrder order = SortOrderAscending,
                           SortAttribute sortAttributes = SortAttributeNone,
                           const std::string& strExtensions = "");

private:
  ISlideShowDelegate* m_delegate;
};
