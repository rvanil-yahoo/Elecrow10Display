#pragma once

#include <FS.h>
#include <vfs_api.h>

namespace odf {

class MountedFileSystem : public fs::FS {
 public:
  MountedFileSystem() : fs::FS(std::make_shared<VFSImpl>()) {}

  void setMountpoint(const char* path) {
    _impl->mountpoint(path);
  }
};

inline MountedFileSystem& frameStorage() {
  static MountedFileSystem storage;
  return storage;
}

}  // namespace odf
