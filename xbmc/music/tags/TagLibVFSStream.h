/*
 *  Copyright (C) 2005-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "filesystem/File.h"

#include <taglib/taglib.h>
#include <taglib/tiostream.h>

namespace MUSIC_INFO
{
  class TagLibVFSStream : public TagLib::IOStream
  {
  public:
    /*!
     * Construct a File object and opens the \a file.  \a file should be a
     * be an XBMC Vfile.
     */
    TagLibVFSStream(const std::string& strFileName, bool readOnly);

    /*!
     * Destroys this ByteVectorStream instance.
     */
    virtual ~TagLibVFSStream();

    /*!
     * Returns the file name in the local file system encoding.
     */
    virtual TagLib::FileName name() const;

    /*!
     * Reads a block of size \a length at the current get pointer.
     */
#if (TAGLIB_MAJOR_VERSION >= 2)
    virtual TagLib::ByteVector readBlock(size_t length);
#else
    virtual TagLib::ByteVector readBlock(TagLib::ulong length);
#endif

    /*!
     * Attempts to write the block \a data at the current get pointer.  If the
     * file is currently only opened read only -- i.e. readOnly() returns true --
     * this attempts to reopen the file in read/write mode.
     *
     * \note This should be used instead of using the streaming output operator
     * for a ByteVector.  And even this function is significantly slower than
     * doing output with a char[].
     */
    virtual void writeBlock(const TagLib::ByteVector &data);

    /*!
     * Insert \a data at position \a start in the file overwriting \a replace
     * bytes of the original content.
     *
     * \note This method is slow since it requires rewriting all of the file
     * after the insertion point.
     */
#if (TAGLIB_MAJOR_VERSION >= 2)
    virtual void insert(const TagLib::ByteVector& data,
                TagLib::offset_t start = 0,
                size_t replace = 0);
#else
    virtual void insert(const TagLib::ByteVector &data, TagLib::ulong start = 0, TagLib::ulong replace = 0);
#endif

    /*!
     * Removes a block of the file starting a \a start and continuing for
     * \a length bytes.
     *
     * \note This method is slow since it involves rewriting all of the file
     * after the removed portion.
     */
#if (TAGLIB_MAJOR_VERSION >= 2)
    virtual void removeBlock(TagLib::offset_t start = 0, size_t length = 0);
#else
    virtual void removeBlock(TagLib::ulong start = 0, TagLib::ulong length = 0);
#endif

    /*!
     * Returns true if the file is read only (or if the file can not be opened).
     */
    virtual bool readOnly() const;

    /*!
     * Since the file can currently only be opened as an argument to the
     * constructor (sort-of by design), this returns if that open succeeded.
     */
    virtual bool isOpen() const;

    /*!
     * Move the I/O pointer to \a offset in the file from position \a p.  This
     * defaults to seeking from the beginning of the file.
     *
     * \see Position
     */
#if (TAGLIB_MAJOR_VERSION >= 2)
    virtual void seek(TagLib::offset_t offset, TagLib::IOStream::Position p = Beginning);
#else
    virtual void seek(long offset, TagLib::IOStream::Position p = Beginning);
#endif

    /*!
     * Reset the end-of-file and error flags on the file.
     */
    virtual void clear();

    /*!
     * Returns the current offset within the file.
     */
#if (TAGLIB_MAJOR_VERSION >= 2)
    virtual TagLib::offset_t tell() const;
#else
    virtual long tell() const;
#endif

    /*!
     * Returns the length of the file.
     */
#if (TAGLIB_MAJOR_VERSION >= 2)
    virtual TagLib::offset_t length();
#else
    virtual long length();
#endif

    /*!
     * Truncates the file to a \a length.
     */
#if (TAGLIB_MAJOR_VERSION >= 2)
    virtual void truncate(TagLib::offset_t length);
#else
    virtual void truncate(long length);
#endif

  protected:
    /*!
     * Returns the buffer size that is used for internal buffering.
     */
#if (TAGLIB_MAJOR_VERSION >= 2)
    static unsigned int bufferSize() { return 1024; }
#else
    static TagLib::uint bufferSize() { return 1024; }
#endif

  private:
    std::string   m_strFileName;
    XFILE::CFile  m_file;
    bool          m_bIsReadOnly;
    bool          m_bIsOpen;
  };
}

