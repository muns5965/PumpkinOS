#include <PalmOS.h>

#include "pumpkin.h"
#include "RegistryMgr.h"
#include "bytes.h"
#include "vfs.h"
#include "util.h"
#include "deploy.h"
#include "debug.h"

void pumpkin_remove_locks(vfs_session_t *session, char *path) {
  vfs_dir_t *dir;
  vfs_ent_t *ent;
  char buf[VFS_PATH];

  if ((dir = vfs_opendir(session, path)) != NULL) {
    for (;;) {
      ent = vfs_readdir(dir);
      if (ent == NULL) break;
      if (ent->type != VFS_DIR) continue;
      if (ent->name[0] == '.') continue;
      sys_snprintf(buf, VFS_PATH-1, "%s%s/lock", path, ent->name);
      vfs_unlink(session, buf);
    }
    vfs_closedir(dir);
  }
}

void pumpkin_registry_create(UInt32 creator) {
  RegFlagsType regFlags;
  RegOsType regOS;
  RegDimensionType regDim;
  RegPositionType regPos;
  RegRunFlagsType regRunFlags;
  RegHeapType regHeap;
  DmOpenRef dbRef;
  MemHandle h;
  UInt16 width, height, heapSize, heapAlign;
  UInt8 *ptr;
  int swidth, sheight;

  pumpkin_get_window(&swidth, &sheight);
  width = APP_SCREEN_WIDTH;
  height = APP_SCREEN_HEIGHT;
  if (pumpkin_get_density() == kDensityLow) {
    width /= 2;
    height /= 2;
  }
  heapSize = 0;
  heapAlign = 0;

  if ((dbRef = DmOpenDatabaseByTypeCreator(sysFileTApplication, creator, dmModeReadOnly)) != NULL)  {
    if ((h = DmGet1Resource(sysRsrcTypeWinD, 1)) != NULL) {
      if ((ptr = MemHandleLock(h)) != NULL) {
        get2b(&width, ptr, 0);
        get2b(&height, ptr, 2);
        if (pumpkin_get_density() == kDensityLow) {
          width /= 2;
          height /= 2;
        }
        MemHandleUnlock(h);
      }
      DmReleaseResource(h);
    }
    if ((h = DmGet1Resource(sysRsrcTypeHeap, 1)) != NULL) {
      if ((ptr = MemHandleLock(h)) != NULL) {
        get2b(&heapSize, ptr, 0);
        get2b(&heapAlign, ptr, 2);
        MemHandleUnlock(h);
      }
      DmReleaseResource(h);
    }
    DmCloseDatabase(dbRef);
  }

  if (swidth > 0 && width > swidth) width = swidth;
  if (sheight > 0 && height > sheight) height = sheight;

  regFlags.flags = 0;
  pumpkin_reg_set(creator, regFlagsID, &regFlags, sizeof(RegFlagsType));

  regOS.version = pumpkin_get_default_osversion();
  pumpkin_reg_set(creator, regOsID, &regOS, sizeof(RegOsType));

  regDim.width = width;
  regDim.height = height;
  pumpkin_reg_set(creator, regDimensionID, &regDim, sizeof(RegDimensionType));

  regPos.x = (swidth - regDim.width) / 2;
  regPos.y = (sheight - regDim.height) / 2;
  pumpkin_reg_set(creator, regPositionID, &regPos, sizeof(RegPositionType));

  regRunFlags.flags = regRunFlagFirstRun;
  pumpkin_reg_set(creator, regRunFlagsID, &regRunFlags, sizeof(RegRunFlagsType));

  regHeap.heapSize = heapSize;
  regHeap.heapAlign = heapAlign;
  pumpkin_reg_set(creator, regHeapID, &regHeap, sizeof(RegHeapType));
}

// CellVic files (.cvx programs, .cvd data) are not Palm databases. Each one is
// stored as a database of creator 'CvMd' for the CellVic module (an application,
// tools/cvx/module), which the Launcher calls after an install: record 0 is
// the module's, the file follows in pieces. All the conversion is the module's,
// so that a newer module is all it takes to change it. The file is stored as a
// new one ("....new"): the module puts it in the place of the one it kept once
// it could make the application, and tells the user how it went.
#define CELLVIC_CREATOR 'CvMd'
#define CELLVIC_PIECE   32000
#define CELLVIC_STATE   36
#define CELLVIC_COMPLETE 1  // first byte of record 0: the whole file is there

static uint32_t be32_at(const uint8_t *p) {
  return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

static int cellvic_record(DmOpenRef db, const uint8_t *p, uint32_t size) {
  UInt16 index = dmMaxRecordIndex;
  MemHandle h;
  void *rec;

  if ((h = DmNewRecord(db, &index, size)) == NULL) return -1;
  if ((rec = MemHandleLock(h)) != NULL) {
    if (p) DmWrite(rec, 0, p, size);
    else DmSet(rec, 0, size, 0);
    MemHandleUnlock(h);
  }
  DmReleaseRecord(db, index, true);
  return rec ? 0 : -1;
}

static int cellvic_keep(vfs_session_t *session, char *path, int program, char *outName, const char **reason) {
  vfs_file_t *f;
  char key[dmDBNameLength];
  uint32_t size, off, n, at, i;
  uint8_t *p = NULL;
  DmOpenRef db;
  LocalID dbID;
  int r = -1;

  *reason = "could not read the file";
  if ((f = vfs_open(session, path, VFS_READ)) == NULL) return -1;
  size = vfs_seek(f, 0, 1);
  vfs_seek(f, 0, 0);
  if (size > 96 && size < 4 * 1024 * 1024 && (p = sys_malloc(size)) != NULL && vfs_read(f, p, size) == size) {
    sys_memset(key, 0, sizeof(key));
    if (program) {
      // one per program: a new version of a file takes the place of the old
      sys_snprintf(key, sizeof(key)-1, "CVX-%08x.new", be32_at(p));
      at = be32_at(p + 4) - 0x70000;
      sys_strcpy(outName, "Cv ");
      for (i = 0; i < 28 && at < size && at + i < size && p[at + i]; i++) outName[3 + i] = p[at + i];
      outName[3 + i] = 0;
    } else {
      sys_snprintf(key, sizeof(key)-1, "CVD-%.20s.new", (char *)p);
      sys_strncpy(outName, key, dmDBNameLength - 1);
    }
    if ((dbID = DmFindDatabase(0, key)) != 0) {
      DmDeleteDatabase(0, dbID);
    }
    *reason = "could not store the CellVic file";
    if (DmCreateDatabase(0, key, CELLVIC_CREATOR, program ? 'CVXn' : 'CVDn', false) == errNone &&
        (dbID = DmFindDatabase(0, key)) != 0 && (db = DmOpenDatabase(0, dbID, dmModeReadWrite)) != NULL) {
      r = cellvic_record(db, NULL, CELLVIC_STATE);
      for (off = 0; r == 0 && off < size; off += n) {
        n = size - off > CELLVIC_PIECE ? CELLVIC_PIECE : size - off;
        r = cellvic_record(db, p + off, n);
      }
      if (r == 0) {
        MemHandle h = DmGetRecord(db, 0);
        uint8_t *rec = h ? MemHandleLock(h) : NULL, flags = CELLVIC_COMPLETE;
        if (rec) {
          DmWrite(rec, 0, &flags, 1);
          MemHandleUnlock(h);
        }
        if (h) DmReleaseRecord(db, 0, true);
        if (!rec) r = -1;
      }
      DmCloseDatabase(db);
      if (r != 0) DmDeleteDatabase(0, dbID);
    }
  }
  if (p) sys_free(p);
  vfs_close(f);

  return r == 0 ? 1 : -1;
}

// The CellVic module which comes with PumpkinOS does not replace a newer one
// which the user installed. The version is the one of the PRC header.
static int cellvic_newer_installed(const uint8_t *header, LocalID dbID) {
  UInt32 creator;
  UInt16 version = 0;

  get4b(&creator, (uint8_t *)header, dmDBNameLength + 32);
  if (creator != CELLVIC_CREATOR) return 0;
  if (DmDatabaseInfo(0, dbID, NULL, NULL, &version, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL) != errNone) return 0;
  return version > (header[34] << 8 | header[35]);
}

static int pumpkin_deploy_file_session(vfs_session_t *session, char *path, void (*callback)(void *data, char *msg), void *data, char *outName, int *updated, const char **reason) {
  vfs_file_t *f;
  LocalID dbID;
  UInt32 type, creator;
  char name[dmDBNameLength], stype[8], screator[8], *ext;
  uint32_t size, hsize;
  uint8_t *p;
  int r = -1;

  *reason = "not a Palm app or database";
  *updated = 0;
  outName[0] = 0;
  if (path && (ext = getext(path)) != NULL && (!sys_strcasecmp(ext, "cvx") || !sys_strcasecmp(ext, "cvd"))) {
    return cellvic_keep(session, path, !sys_strcasecmp(ext, "cvx"), outName, reason);
  }
  if (path && (ext = getext(path)) != NULL && (!sys_strcasecmp(ext, "prc") || !sys_strcasecmp(ext, "pdb") || !sys_strcasecmp(ext, "pqa"))) {
    *reason = "could not read the file";
    if ((f = vfs_open(session, path, VFS_READ)) != NULL) {
      size = vfs_seek(f, 0, 1);
      hsize = 78;
      if (size > hsize && size != 0xfffffffful) {
        vfs_seek(f, 0, 0);
        if ((p = sys_malloc(size)) != NULL) {
          if (vfs_read(f, p, hsize) == hsize) {
            sys_memset(name, 0, dmDBNameLength);
            sys_memcpy(name, p, dmDBNameLength - 1);
            if (name[0]) {
              sys_strncpy(outName, name, dmDBNameLength - 1);
              if ((dbID = DmFindDatabase(0, name)) != 0 && cellvic_newer_installed(p, dbID)) {
                debug(DEBUG_INFO, PUMPKINOS, "keeping the newer \"%s\"", name);
                sys_free(p);
                vfs_close(f);
                return 1; // nothing to do, nothing to tell
              }
              if ((dbID = DmFindDatabase(0, name)) != 0) {
                debug(DEBUG_INFO, PUMPKINOS, "deleting old version of \"%s\"", name);
                DmDeleteDatabase(0, dbID);
                *updated = 1;
              }
              if (vfs_read(f, p + hsize, size - hsize) == size - hsize) {
                get4b(&type, p, dmDBNameLength + 28);
                get4b(&creator, p, dmDBNameLength + 32);
                pumpkin_id2s(type, stype);
                pumpkin_id2s(creator, screator);
                debug(DEBUG_INFO, PUMPKINOS, "installing new version of \"%s\" type '%s' creator '%s' from \"%s\"", name, stype, screator, path);

                if (DmCreateDatabaseFromImageEx(p, size) == errNone) {
                  if ((dbID = DmFindDatabase(0, name)) != 0) {
                    debug(DEBUG_INFO, PUMPKINOS, "installed \"%s\"", name);
                    if (type == sysFileTApplication) {
                      pumpkin_registry_create(creator);
                    }
                    r = 0;
                  }
                } else {
                  debug(DEBUG_ERROR, PUMPKINOS, "error installing \"%s\"", name);
                  *reason = "the database is damaged";
                }
              }
            } else {
              debug(DEBUG_ERROR, PUMPKINOS, "empty name");
              *reason = "the database has no name";
            }
          }
          sys_free(p);
        }
      }
      vfs_close(f);
    }
  }

  return r;
}

int pumpkin_deploy_from_image(vfs_session_t *session, uint8_t *p, uint32_t size) {
  LocalID dbID;
  UInt32 type, creator;
  char name[dmDBNameLength], stype[8], screator[8];
  uint32_t hsize;
  int r = -1;

  hsize = 78;
  if (size > hsize) {
    sys_memset(name, 0, dmDBNameLength);
    sys_memcpy(name, p, dmDBNameLength - 1);
    if (name[0]) {
      if ((dbID = DmFindDatabase(0, name)) != 0) {
        debug(DEBUG_INFO, PUMPKINOS, "deleting old version of \"%s\"", name);
        DmDeleteDatabase(0, dbID);
      }
      get4b(&type, p, dmDBNameLength + 28);
      get4b(&creator, p, dmDBNameLength + 32);
      pumpkin_id2s(type, stype);
      pumpkin_id2s(creator, screator);
      debug(DEBUG_INFO, PUMPKINOS, "installing new version of \"%s\" type '%s' creator '%s' from memory", name, stype, screator);

      if (DmCreateDatabaseFromImage(p) == errNone) {
        debug(DEBUG_INFO, PUMPKINOS, "installed \"%s\"", name);
        if (type == sysFileTApplication) {
          pumpkin_registry_create(creator);
        }
        r = 0;
      } else {
        debug(DEBUG_ERROR, PUMPKINOS, "error installing \"%s\"", name);
      }
    }
  }

  return r;
}

static void report_add(deploy_report_t *report, char *file, char *name, int ok, int updated, const char *reason) {
  int len;

  if (report == NULL) return;
  if (ok) {
    if (updated) report->updated++; else report->installed++;
    sys_strncpy(report->last, name, sizeof(report->last) - 1);
    len = sys_strlen(report->names);
    if (len + sys_strlen(name) + 3 < (int)sizeof(report->names)) {
      if (len) sys_strcat(report->names, ", ");
      sys_strcat(report->names, name);
    }
  } else {
    if (report->failed++ == 0) {
      sys_strncpy(report->failFile, file, sizeof(report->failFile) - 1);
      sys_strncpy(report->failReason, reason, sizeof(report->failReason) - 1);
    }
  }
}

int pumpkin_deploy_files_session(vfs_session_t *session, char *path, void (*callback)(void *data, char *msg), void *data) {
  return pumpkin_deploy_files_report(session, path, callback, data, NULL);
}

int pumpkin_deploy_files_report(vfs_session_t *session, char *path, void (*callback)(void *data, char *msg), void *data, deploy_report_t *report) {
  vfs_dir_t *dir;
  vfs_ent_t *ent;
  char *ext, buf[VFS_PATH], name[dmDBNameLength];
  const char *reason;
  int rr, updated, r = -1;

  if (path) {
    if ((dir = vfs_opendir(session, path)) != NULL) {
      for (r = 0;;) {
        if ((ent = vfs_readdir(dir)) == NULL) break;
        if (ent->type != VFS_FILE) continue;
        ext = getext(ent->name);
        if (ext == NULL) continue;
        sys_memset(buf, 0, sizeof(buf));
        sys_snprintf(buf, sizeof(buf)-1, "%s/%s", path, ent->name);
        if (!sys_strcasecmp(ext, "prc") || !sys_strcasecmp(ext, "pdb") || !sys_strcasecmp(ext, "pqa") ||
            !sys_strcasecmp(ext, "cvx") || !sys_strcasecmp(ext, "cvd")) {
          if (callback) callback(data, ent->name);
          rr = pumpkin_deploy_file_session(session, buf, callback, data, name, &updated, &reason);
          if (rr != 1) report_add(report, ent->name, name, rr == 0, updated, reason);
          vfs_unlink(session, buf);
          if (rr == 0) {
            r++;
          } else if (rr != 1) {
            debug(DEBUG_ERROR, PUMPKINOS, "pumpkin_deploy_files: error deploying \"%s\"", ent->name);
          }
        } else {
          vfs_unlink(session, buf);
          report_add(report, ent->name, NULL, 0, 0, "not a Palm app or database");
          debug(DEBUG_ERROR, PUMPKINOS, "pumpkin_deploy_files: cannot deploy file \"%s\"", ent->name);
        }
      }
      vfs_closedir(dir);
    }
  }

  return r;
}
