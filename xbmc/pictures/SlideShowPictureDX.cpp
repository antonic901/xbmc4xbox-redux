/*
 *  Copyright (C) 2005-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "SlideShowPictureDX.h"

#include "ServiceBroker.h"
#include "guilib/Texture.h"
#include "windowing/GraphicContext.h"

#include <boost/move/make_unique.hpp>

#define PICTURE_VIEW_BOX_COLOR      0xffffff00 // YELLOW

boost::movelib::unique_ptr<CSlideShowPic> CSlideShowPic::CreateSlideShowPicture()
{
  return boost::movelib::unique_ptr<CSlideShowPic>(new CSlideShowPicDX());
}

void CSlideShowPicDX::Render(float* x, float* y, CTexture* pTexture, UTILS::COLOR::Color color)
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

  // Set state to render the image
  if (pTexture != NULL)
  {
    CServiceBroker::GetWinSystem()->GetGfxContext().Get3DDevice()->SetTexture( 0, pTexture->GetTextureObject() );
  }

  CServiceBroker::GetWinSystem()->GetGfxContext().Get3DDevice()->SetTextureStageState( 0, D3DTSS_COLOROP, D3DTOP_MODULATE );
  CServiceBroker::GetWinSystem()->GetGfxContext().Get3DDevice()->SetTextureStageState( 0, D3DTSS_COLORARG1, D3DTA_TEXTURE );
  CServiceBroker::GetWinSystem()->GetGfxContext().Get3DDevice()->SetTextureStageState( 0, D3DTSS_COLORARG2, D3DTA_DIFFUSE );
  CServiceBroker::GetWinSystem()->GetGfxContext().Get3DDevice()->SetTextureStageState( 0, D3DTSS_ALPHAOP, D3DTOP_MODULATE );
  CServiceBroker::GetWinSystem()->GetGfxContext().Get3DDevice()->SetTextureStageState( 0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE );
  CServiceBroker::GetWinSystem()->GetGfxContext().Get3DDevice()->SetTextureStageState( 0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE );
  CServiceBroker::GetWinSystem()->GetGfxContext().Get3DDevice()->SetTextureStageState( 1, D3DTSS_COLOROP, D3DTOP_DISABLE );
  CServiceBroker::GetWinSystem()->GetGfxContext().Get3DDevice()->SetTextureStageState( 1, D3DTSS_ALPHAOP, D3DTOP_DISABLE );
  CServiceBroker::GetWinSystem()->GetGfxContext().Get3DDevice()->SetTextureStageState( 0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP );
  CServiceBroker::GetWinSystem()->GetGfxContext().Get3DDevice()->SetTextureStageState( 0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP );
  CServiceBroker::GetWinSystem()->GetGfxContext().Get3DDevice()->SetTextureStageState( 0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR /*g_settings.m_minFilter*/ );
  CServiceBroker::GetWinSystem()->GetGfxContext().Get3DDevice()->SetTextureStageState( 0, D3DTSS_MINFILTER, D3DTEXF_LINEAR /*g_settings.m_maxFilter*/ );
  CServiceBroker::GetWinSystem()->GetGfxContext().Get3DDevice()->SetRenderState( D3DRS_ZENABLE, FALSE );
  CServiceBroker::GetWinSystem()->GetGfxContext().Get3DDevice()->SetRenderState( D3DRS_FOGENABLE, FALSE );
  CServiceBroker::GetWinSystem()->GetGfxContext().Get3DDevice()->SetRenderState( D3DRS_FOGTABLEMODE, D3DFOG_NONE );
  if (color == PICTURE_VIEW_BOX_COLOR)
    CServiceBroker::GetWinSystem()->GetGfxContext().Get3DDevice()->SetRenderState( D3DRS_FILLMODE, D3DFILL_WIREFRAME );
  else
    CServiceBroker::GetWinSystem()->GetGfxContext().Get3DDevice()->SetRenderState( D3DRS_FILLMODE, D3DFILL_SOLID );
  CServiceBroker::GetWinSystem()->GetGfxContext().Get3DDevice()->SetRenderState( D3DRS_CULLMODE, D3DCULL_CCW );
  CServiceBroker::GetWinSystem()->GetGfxContext().Get3DDevice()->SetRenderState( D3DRS_ALPHABLENDENABLE, TRUE );
  CServiceBroker::GetWinSystem()->GetGfxContext().Get3DDevice()->SetRenderState( D3DRS_SRCBLEND, D3DBLEND_SRCALPHA );
  CServiceBroker::GetWinSystem()->GetGfxContext().Get3DDevice()->SetRenderState( D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA );
  CServiceBroker::GetWinSystem()->GetGfxContext().Get3DDevice()->SetRenderState( D3DRS_YUVENABLE, FALSE);
  CServiceBroker::GetWinSystem()->GetGfxContext().Get3DDevice()->SetVertexShader( FVF_VERTEX );

  // Render the image
  if (pTexture != NULL)
  {
    CServiceBroker::GetWinSystem()->GetGfxContext().Get3DDevice()->DrawPrimitiveUP( D3DPT_QUADLIST, 1, vertex, sizeof(VERTEX) );
    CServiceBroker::GetWinSystem()->GetGfxContext().Get3DDevice()->SetTexture(0, NULL);
  }
  else
    CServiceBroker::GetWinSystem()->GetGfxContext().Get3DDevice()->DrawPrimitiveUP( D3DPT_LINESTRIP, 4, vertex, sizeof(VERTEX) );
}
