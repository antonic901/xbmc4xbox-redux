/*
 *  Copyright (C) 2005-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "include.h"
#include "GUIFontTTFDX8.h"

#include "ServiceBroker.h"
#include "TextureDX8.h"
#include "windowing/WinSystem.h"

#include FT_GLYPH_H

namespace
{
const int MAX_GLYPHS_PER_TEXT_LINE = 1024; // max number of glyphs per text line expect to use
} /* namespace */

CGUIFontTTF* CGUIFontTTF::CreateGUIFontTTF(const std::string& fontIdent)
{
  return new CGUIFontTTFDX8(fontIdent);
}

CGUIFontTTFDX8::CGUIFontTTFDX8(const std::string& fontIdent)
  : CGUIFontTTF(fontIdent), m_numCharactersRendered(0)
{
}

bool CGUIFontTTFDX8::FirstBegin()
{
  LPDIRECT3DDEVICE8 m_pD3DDevice =
      static_cast<LPDIRECT3DDEVICE8>(CServiceBroker::GetWinSystem()->GetHWContext());

  // just have to blit from our texture.
  m_texture->BindToUnit(0);

  m_pD3DDevice->SetTextureStageState(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
  m_pD3DDevice->SetTextureStageState(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
  m_pD3DDevice->SetTextureStageState(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
  m_pD3DDevice->SetTextureStageState(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
  m_pD3DDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1); // only use diffuse
  m_pD3DDevice->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
  m_pD3DDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
  m_pD3DDevice->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
  m_pD3DDevice->SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);

  // no other texture stages needed
  m_pD3DDevice->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);

  m_pD3DDevice->SetRenderState(D3DRS_ZENABLE, FALSE);
  m_pD3DDevice->SetRenderState(D3DRS_FOGENABLE, FALSE);
  m_pD3DDevice->SetRenderState(D3DRS_FILLMODE, D3DFILL_SOLID);
  m_pD3DDevice->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
  m_pD3DDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
  m_pD3DDevice->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
  m_pD3DDevice->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
  m_pD3DDevice->SetRenderState(D3DRS_LIGHTING, FALSE);

  m_pD3DDevice->SetVertexShader(D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1);

  // Render the image
  m_pD3DDevice->SetScreenSpaceOffset(-0.5f, -0.5f);
  m_pD3DDevice->Begin(D3DPT_QUADLIST);

  return true;
}

void CGUIFontTTFDX8::Draw(const float* x,
                          const float* y,
                          const float* z,
                          const CRect& texture,
                          UTILS::COLOR::Color color)
{
  m_numCharactersRendered++;

  LPDIRECT3DDEVICE8 m_pD3DDevice =
      static_cast<LPDIRECT3DDEVICE8>(CServiceBroker::GetWinSystem()->GetHWContext());
  if (m_numCharactersRendered >= MAX_GLYPHS_PER_TEXT_LINE)
  { // we're pushing the (undocumented) limits of xbox here
    m_pD3DDevice->End();
    m_pD3DDevice->Begin(D3DPT_QUADLIST);
    m_numCharactersRendered = 1;
  }
  m_pD3DDevice->SetVertexDataColor(D3DVSDE_DIFFUSE, color);

  m_pD3DDevice->SetVertexData2f(D3DVSDE_TEXCOORD0, texture.x1, texture.y1);
  m_pD3DDevice->SetVertexData4f(D3DVSDE_VERTEX, x[0], y[0], z[0], 1);
  m_pD3DDevice->SetVertexData2f(D3DVSDE_TEXCOORD0, texture.x2, texture.y1);
  m_pD3DDevice->SetVertexData4f(D3DVSDE_VERTEX, x[1], y[1], z[1], 1);
  m_pD3DDevice->SetVertexData2f(D3DVSDE_TEXCOORD0, texture.x2, texture.y2);
  m_pD3DDevice->SetVertexData4f(D3DVSDE_VERTEX, x[2], y[2], z[2], 1);
  m_pD3DDevice->SetVertexData2f(D3DVSDE_TEXCOORD0, texture.x1, texture.y2);
  m_pD3DDevice->SetVertexData4f(D3DVSDE_VERTEX, x[3], y[3], z[3], 1);
}

void CGUIFontTTFDX8::LastEnd()
{
  if (!m_texture)
    return;

  LPDIRECT3DDEVICE8 m_pD3DDevice =
      static_cast<LPDIRECT3DDEVICE8>(CServiceBroker::GetWinSystem()->GetHWContext());

  m_pD3DDevice->End();
  m_pD3DDevice->SetScreenSpaceOffset(0, 0);
  m_pD3DDevice->SetTexture(0, NULL);
  m_pD3DDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
  m_numCharactersRendered = 0;
}

boost::movelib::unique_ptr<CTexture> CGUIFontTTFDX8::ReallocTexture(unsigned int& newHeight)
{
  boost::movelib::unique_ptr<CTexture> newTexture =
      CTexture::CreateTexture(m_textureWidth, newHeight, XB_FMT_A8);
  if (!newTexture || !newTexture->GetPixels())
    return boost::movelib::unique_ptr<CTexture>();

  // clear texture, doesn't cost much
  memset(newTexture->GetPixels(), 0, newTexture->GetPitch() * newTexture->GetTextureHeight());
  newTexture->LoadToGPU();

  if (m_texture)
  { // copy across from our current one using gpu
    LPDIRECT3DDEVICE8 m_pD3DDevice =
        static_cast<LPDIRECT3DDEVICE8>(CServiceBroker::GetWinSystem()->GetHWContext());
    LPDIRECT3DTEXTURE8 target = static_cast<CDX8Texture*>(newTexture.get())->GetTextureObject();
    LPDIRECT3DTEXTURE8 source = static_cast<CDX8Texture*>(m_texture.get())->GetTextureObject();
    LPDIRECT3DSURFACE8 pTarget = NULL, pSource = NULL;
    bool result = target->GetSurfaceLevel(0, &pTarget) == D3D_OK &&
                  source->GetSurfaceLevel(0, &pSource) == D3D_OK &&
                  m_pD3DDevice->CopyRects(pSource, NULL, 0, pTarget, NULL) == D3D_OK;

    SAFE_RELEASE(pTarget);
    SAFE_RELEASE(pSource);
    if (!result)
      return boost::movelib::unique_ptr<CTexture>();
  }

  // correct texture sizes
  m_textureHeight = newTexture->GetTextureHeight();
  m_textureWidth = newTexture->GetTextureWidth();

  return boost::move(newTexture);
}

bool CGUIFontTTFDX8::CopyCharToTexture(
    FT_BitmapGlyph bitGlyph, unsigned int x1, unsigned int y1, unsigned int x2, unsigned int y2)
{
  FT_Bitmap bitmap = bitGlyph->bitmap;

  // render this onto our normal texture using gpu
  LPDIRECT3DTEXTURE8 texture = static_cast<CDX8Texture*>(m_texture.get())->GetTextureObject();
  LPDIRECT3DSURFACE8 target;
  if (texture->GetSurfaceLevel(0, &target) != D3D_OK)
    return false;

  RECT sourcerect = {0, 0, bitmap.width, bitmap.rows};
  RECT targetrect = {x1, y1, x2, y2};

  bool result = D3DXLoadSurfaceFromMemory(target, NULL, &targetrect,
                                          bitmap.buffer, D3DFMT_LIN_A8, bitmap.pitch, NULL, &sourcerect,
                                          D3DX_FILTER_NONE, 0x00000000) == D3D_OK;

  SAFE_RELEASE(target);
  return result;
}
