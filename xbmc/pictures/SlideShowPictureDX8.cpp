/*
 *  Copyright (C) 2005-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "SlideShowPictureDX8.h"

#include "ServiceBroker.h"
#include "guilib/Texture.h"
#include "windowing/WinSystem.h"

#include <boost/move/make_unique.hpp>

#define PICTURE_VIEW_BOX_COLOR      0xffffff00 // YELLOW

boost::movelib::unique_ptr<CSlideShowPic> CSlideShowPic::CreateSlideShowPicture()
{
  return boost::movelib::unique_ptr<CSlideShowPic>(new CSlideShowPicDX8());
}

void CSlideShowPicDX8::Render(float* x, float* y, CTexture* pTexture, UTILS::COLOR::Color color)
{
  struct VERTEX
  {
    D3DXVECTOR4 p;
    D3DCOLOR col;
    FLOAT tu, tv;
  };
  static const DWORD FVF_VERTEX = D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1;

  VERTEX vertex[5];

  for (int i = 0; i < 4; i++)
  {
    vertex[i].p = D3DXVECTOR4( x[i], y[i], 0, 0 );
    vertex[i].tu = 0;
    vertex[i].tv = 0;
    vertex[i].col = color;
  }

  vertex[1].tu = static_cast<float>(GetWidth());
  vertex[2].tu = static_cast<float>(GetWidth());
  vertex[2].tv = static_cast<float>(GetHeight());
  vertex[3].tv = static_cast<float>(GetHeight());
  vertex[4] = vertex[0]; // Not used when pTexture != NULL

  LPDIRECT3DDEVICE8 device =
      static_cast<LPDIRECT3DDEVICE8>(CServiceBroker::GetWinSystem()->GetHWContext());
  // Set state to render the image
  if (pTexture != NULL)
  {
    pTexture->BindToUnit(0);
  }

  device->SetTextureStageState( 0, D3DTSS_COLOROP, D3DTOP_MODULATE );
  device->SetTextureStageState( 0, D3DTSS_COLORARG1, D3DTA_TEXTURE );
  device->SetTextureStageState( 0, D3DTSS_COLORARG2, D3DTA_DIFFUSE );
  device->SetTextureStageState( 0, D3DTSS_ALPHAOP, D3DTOP_MODULATE );
  device->SetTextureStageState( 0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE );
  device->SetTextureStageState( 0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE );
  device->SetTextureStageState( 1, D3DTSS_COLOROP, D3DTOP_DISABLE );
  device->SetTextureStageState( 1, D3DTSS_ALPHAOP, D3DTOP_DISABLE );
  device->SetTextureStageState( 0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP );
  device->SetTextureStageState( 0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP );
  device->SetTextureStageState( 0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR /*g_settings.m_minFilter*/ );
  device->SetTextureStageState( 0, D3DTSS_MINFILTER, D3DTEXF_LINEAR /*g_settings.m_maxFilter*/ );
  device->SetRenderState( D3DRS_ZENABLE, FALSE );
  device->SetRenderState( D3DRS_FOGENABLE, FALSE );
  device->SetRenderState( D3DRS_FOGTABLEMODE, D3DFOG_NONE );
  if (color == PICTURE_VIEW_BOX_COLOR)
    device->SetRenderState( D3DRS_FILLMODE, D3DFILL_WIREFRAME );
  else
    device->SetRenderState( D3DRS_FILLMODE, D3DFILL_SOLID );
  device->SetRenderState( D3DRS_CULLMODE, D3DCULL_CCW );
  device->SetRenderState( D3DRS_ALPHABLENDENABLE, TRUE );
  device->SetRenderState( D3DRS_SRCBLEND, D3DBLEND_SRCALPHA );
  device->SetRenderState( D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA );
  device->SetRenderState( D3DRS_YUVENABLE, FALSE);
  device->SetVertexShader( FVF_VERTEX );

  // Render the image
  if (pTexture != NULL)
  {
    device->DrawPrimitiveUP( D3DPT_QUADLIST, 1, vertex, sizeof(VERTEX) );
    device->SetTexture(0, NULL);
  }
  else
    device->DrawPrimitiveUP( D3DPT_LINESTRIP, 4, vertex, sizeof(VERTEX) );
}
