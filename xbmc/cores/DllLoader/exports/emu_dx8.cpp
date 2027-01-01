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

#include "system.h"
#include "emu_dx8.h"
#include "ServiceBroker.h"
#include "filesystem/SpecialProtocol.h"
#include "windowing/WinSystem.h"

extern "C"
{
  void OutputDebug(char* strDebug)
  {
    OutputDebugString(strDebug);
  }
  void d3dSetTextureStageState( int x, DWORD dwY, DWORD dwZ)
  {
    LPDIRECT3DDEVICE8 device =
        static_cast<LPDIRECT3DDEVICE8>(CServiceBroker::GetWinSystem()->GetHWContext());
    device->SetTextureStageState(x, (D3DTEXTURESTAGESTATETYPE)dwY, dwZ);
  }

  void d3dSetRenderState(DWORD dwY, DWORD dwZ)
  {
    LPDIRECT3DDEVICE8 device =
        static_cast<LPDIRECT3DDEVICE8>(CServiceBroker::GetWinSystem()->GetHWContext());
    device->SetRenderState((D3DRENDERSTATETYPE)dwY, dwZ);
  }
  void d3dGetRenderState(DWORD dwY, DWORD* dwZ)
  {
    LPDIRECT3DDEVICE8 device =
        static_cast<LPDIRECT3DDEVICE8>(CServiceBroker::GetWinSystem()->GetHWContext());
    device->GetRenderState((D3DRENDERSTATETYPE)dwY, dwZ);
  }
  void d3dSetTransform( DWORD dwY, D3DMATRIX* dwZ )
  {
    LPDIRECT3DDEVICE8 device =
        static_cast<LPDIRECT3DDEVICE8>(CServiceBroker::GetWinSystem()->GetHWContext());
    device->SetTransform( (D3DTRANSFORMSTATETYPE)dwY, dwZ );
  }

  bool d3dCreateTexture(unsigned int width, unsigned int height, LPDIRECT3DTEXTURE8 *pTexture)
  {
    LPDIRECT3DDEVICE8 device =
        static_cast<LPDIRECT3DDEVICE8>(CServiceBroker::GetWinSystem()->GetHWContext());
    return (D3D_OK == device->CreateTexture(width, height, 1, 0, D3DFMT_LIN_A8R8G8B8 , D3DPOOL_MANAGED, pTexture));
  }

  void d3dDrawIndexedPrimitive(D3DPRIMITIVETYPE primType, unsigned int minIndex, unsigned int numVertices, unsigned int startIndex, unsigned int primCount)
  {
    LPDIRECT3DDEVICE8 device =
        static_cast<LPDIRECT3DDEVICE8>(CServiceBroker::GetWinSystem()->GetHWContext());
    device->DrawIndexedPrimitive(primType, minIndex, numVertices, startIndex, primCount);
  }

#ifdef _XBOX
  HRESULT WINAPI d3dXCreateTextureFromFileA(LPDIRECT3DDEVICE8 pDevice, LPCSTR pSrcFile, LPDIRECT3DTEXTURE8* ppTexture)
  {
    //TODO: possibly load pSrcFile from memory or cached file if it's a non-local file
    return D3DXCreateTextureFromFileA(pDevice, CSpecialProtocol::TranslatePath(pSrcFile).c_str(), ppTexture);
  }

  HRESULT WINAPI d3dXCreateCubeTextureFromFileA(LPDIRECT3DDEVICE8 pDevice, LPCSTR pSrcFile, LPDIRECT3DCUBETEXTURE8* ppCubeTexture)
  {
    //TODO: possibly load pSrcFile from memory or cached file if it's a non-local file
    return D3DXCreateCubeTextureFromFileA(pDevice, CSpecialProtocol::TranslatePath(pSrcFile).c_str(), ppCubeTexture);
  }

  HRESULT WINAPI d3dXCreateTextureFromFileExA(
    LPDIRECT3DDEVICE8 pDevice,
    LPCSTR pSrcFile,
    UINT Width,
    UINT Height,
    UINT MipLevels,
    DWORD Usage,
    D3DFORMAT Format,
    D3DPOOL Pool,
    DWORD Filter,
    DWORD MipFilter,
    D3DCOLOR ColorKey,
    D3DXIMAGE_INFO* pSrcInfo,
    PALETTEENTRY* pPalette,
    LPDIRECT3DTEXTURE8* ppTexture
  )
  {
    //TODO: possibly load pSrcFile from memory or cached file if it's a non-local file
    return D3DXCreateTextureFromFileExA(pDevice, CSpecialProtocol::TranslatePath(pSrcFile).c_str(), Width, Height, MipLevels, Usage, Format, Pool, Filter, MipFilter, ColorKey, pSrcInfo, pPalette, ppTexture);
  }
#endif
}
