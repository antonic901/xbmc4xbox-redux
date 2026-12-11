cmake_minimum_required(VERSION 3.0.0 FATAL_ERROR)

add_library(cdio STATIC
  src/lib/XBOX/NTScsi.cpp
  src/lib/cdda_interface/common_interface.c
  src/lib/cdda_interface/cooked_interface.c
  src/lib/cdda_interface/interface.c
  src/lib/cdda_interface/scan_devices.c
  src/lib/cdda_interface/smallft.c
  src/lib/cdda_interface/toc.c
  src/lib/cdda_interface/utils.c
  src/lib/driver/FreeBSD/freebsd.c
  src/lib/driver/FreeBSD/freebsd_cam.c
  src/lib/driver/FreeBSD/freebsd_ioctl.c
  src/lib/driver/MSWindows/win32.c
  src/lib/driver/MSWindows/win32_ioctl.c
  src/lib/driver/_cdio_aix.c
  src/lib/driver/_cdio_bsdi.c
  src/lib/driver/_cdio_generic.c
  src/lib/driver/_cdio_linux.c
  src/lib/driver/_cdio_osx.c
  src/lib/driver/_cdio_stdio.c
  src/lib/driver/_cdio_stream.c
  src/lib/driver/_cdio_sunos.c
  src/lib/driver/cd_types.c
  src/lib/driver/cdio.c
  src/lib/driver/cdtext.c
  src/lib/driver/device.c
  src/lib/driver/disc.c
  src/lib/driver/ds.c
  src/lib/driver/image/bincue.c
  src/lib/driver/image/cdrdao.c
  src/lib/driver/image/nrg.c
  src/lib/driver/image_common.c
  src/lib/driver/logging.c
  src/lib/driver/read.c
  src/lib/driver/scsi_mmc.c
  src/lib/driver/sector.c
  src/lib/driver/track.c
  src/lib/driver/util.c
  src/lib/iso9660/iso9660.c
  src/lib/iso9660/iso9660_fs.c
  src/lib/iso9660/xa.c
  src/lib/paranoia/gap.c
  src/lib/paranoia/isort.c
  src/lib/paranoia/overlap.c
  src/lib/paranoia/p_block.c
  src/lib/paranoia/paranoia.c
)
target_compile_definitions(cdio PRIVATE
  _CONSOLE
  HAVE_CONFIG_H
  MSVC
  _XBOX
)

target_include_directories(cdio PRIVATE
  src/lib/XBOX
  src/include
  src/lib
  src/lib/driver
  ./
)
