#ifndef LIBERNT_OFW_ARC_H
#define LIBERNT_OFW_ARC_H

#include <stdint.h>
#include <stddef.h>

/* Minimal ARC definitions for PowerPC NT loaders. */

typedef enum {
    ArcSuccess = 0,
    ArcBadArguments = 1,
    ArcNotFound = 2,
    ArcNotImplemented = 3,
    ArcReadOnly = 4,
    ArcWriteOnly = 5,
    ArcDeviceError = 6,
    ArcIoError = 7,
    ArcNoMemory = 8,
} ARC_STATUS;

typedef enum {
    ArcSystemMemory = 0,
    ArcFirmwarePermanent = 3,
    ArcFirmwareTemporary = 4,
    ArcLoadedProgram = 6,
    ArcFreeMemory = 7,
} ARC_MEMORY_TYPE;

typedef struct {
    ARC_MEMORY_TYPE Type;
    uint32_t BasePage;
    uint32_t PageCount;
} ARC_MEMORY_DESCRIPTOR;

typedef enum {
    ArcOpenReadOnly = 0,
    ArcOpenWriteOnly = 1,
    ArcOpenReadWrite = 2,
} ARC_OPEN_MODE;

typedef enum {
    ArcConsoleInDevice = 0,
    ArcConsoleOutDevice = 1,
    ArcDiskDevice = 2,
} ARC_DEVICE_CLASS;

typedef struct _ARC_FILE_INFORMATION {
    uint64_t StartingAddress;
    uint64_t EndingAddress;
    uint64_t CurrentPosition;
    ARC_DEVICE_CLASS Type;
    uint32_t FileNameLength;
    uint32_t Attributes;
    char FileName[32];
} ARC_FILE_INFORMATION;

typedef struct _ARC_TIME_INFO {
    uint16_t Year;
    uint16_t Month;
    uint16_t Day;
    uint16_t Hour;
    uint16_t Minute;
    uint16_t Second;
    uint16_t Milliseconds;
} ARC_TIME_INFO;

typedef struct _ARC_DISPLAY_STATUS {
    uint16_t CursorX;
    uint16_t CursorY;
    uint16_t CursorMaxX;
    uint16_t CursorMaxY;
    uint8_t  ForegroundColor;
    uint8_t  BackgroundColor;
    uint8_t  HighIntensity;
    uint8_t  Underscored;
    uint8_t  ReverseVideo;
} ARC_DISPLAY_STATUS;

typedef enum {
    ArcFirmwareGetChild = 0,
    ArcFirmwareGetPeer = 1,
    ArcFirmwareGetParent = 2,
    ArcFirmwareGetComponent = 3,
} ARC_CONFIG_CLASS;

typedef enum {
    SystemClass = 0,
    ProcessorClass = 1,
    CacheClass = 2,
    AdapterClass = 3,
    ControllerClass = 4,
    PeripheralClass = 5,
    MemoryClass = 6,
} COMPONENT_CLASS;

typedef enum {
    MultiFunctionAdapter = 2,
    DiskController = 3,
    KeyboardController = 5,
    PointerController = 6,
    DisplayController = 9,
} COMPONENT_TYPE;

typedef struct {
    uint8_t  Version;
    uint8_t  Revision;
    uint8_t  PageCount;
    uint16_t Length;
    uint16_t Key;
    uint32_t AffinityMask;
    uint32_t IdentifierLength;
    uint32_t Identifier;
} ARC_COMPONENT_DATA;

typedef struct _ARC_COMPONENT {
    COMPONENT_CLASS Class;
    COMPONENT_TYPE Type;
    uint32_t Flags;
    uint16_t Version;
    uint16_t Revision;
    uint32_t Key;
    uint32_t AffinityMask;
    uint32_t ConfigurationDataSize;
    uint32_t IdentifierLength;
    const char *Identifier;
} ARC_COMPONENT;

/* Forward declarations for vector table. */
typedef ARC_STATUS (*ARC_CLOSE_FN)(uint32_t fileId);
typedef ARC_STATUS (*ARC_MOUNT_FN)(const char *path, uint32_t op);
typedef ARC_STATUS (*ARC_OPEN_FN)(const char *path, ARC_OPEN_MODE mode, uint32_t *fileId);
typedef ARC_STATUS (*ARC_READ_FN)(uint32_t fileId, void *buf, uint32_t len, uint32_t *count);
typedef ARC_STATUS (*ARC_READ_STATUS_FN)(uint32_t fileId);
typedef ARC_STATUS (*ARC_SEEK_FN)(uint32_t fileId, uint64_t *pos, uint32_t mode);
typedef ARC_STATUS (*ARC_WRITE_FN)(uint32_t fileId, const void *buf, uint32_t len, uint32_t *count);
typedef ARC_STATUS (*ARC_GET_FILE_INFO_FN)(uint32_t fileId, ARC_FILE_INFORMATION *info);
typedef ARC_STATUS (*ARC_GET_TIME_FN)(ARC_TIME_INFO *time);
typedef ARC_STATUS (*ARC_GET_ENV_FN)(const char *name, char *value, uint32_t len);
typedef ARC_STATUS (*ARC_SET_ENV_FN)(const char *name, const char *value);
typedef ARC_STATUS (*ARC_FLUSH_ALL_CACHES_FN)(void);
typedef void (*ARC_REBOOT_FN)(void);
typedef ARC_COMPONENT *(*ARC_GET_COMPONENT_FN)(const char *path);
typedef ARC_COMPONENT *(*ARC_GET_CHILD_FN)(ARC_COMPONENT *component);
typedef ARC_COMPONENT *(*ARC_GET_PEER_FN)(ARC_COMPONENT *component);
typedef ARC_COMPONENT *(*ARC_GET_PARENT_FN)(ARC_COMPONENT *component);
typedef ARC_MEMORY_DESCRIPTOR *(*ARC_GET_MEMORY_DESCRIPTOR_FN)(ARC_MEMORY_DESCRIPTOR *desc);

typedef struct {
    ARC_MOUNT_FN Mount;
    ARC_OPEN_FN Open;
    ARC_CLOSE_FN Close;
    ARC_READ_FN Read;
    ARC_READ_STATUS_FN GetReadStatus;
    ARC_WRITE_FN Write;
    ARC_SEEK_FN Seek;
    void *Create; /* unimplemented */
    void *Delete; /* unimplemented */
    ARC_GET_FILE_INFO_FN GetFileInformation;
    void *SetFileInformation;
} ARC_IO_VECTOR;

typedef struct {
    ARC_GET_COMPONENT_FN GetComponent;
    ARC_GET_CHILD_FN GetChild;
    ARC_GET_PEER_FN GetPeer;
    ARC_GET_PARENT_FN GetParent;
    void *GetData;
    void *AddChild;
    void *DeleteComponent;
    void *GetConfigurationData;
    void *SaveConfiguration;
} ARC_CONFIG_VECTOR;

typedef struct {
    void *Load;
    void *Invoke;
    void *Execute;
    void *Halt;
    void *PowerDown;
    ARC_REBOOT_FN Restart;
    void *Reboot;
    void *EnterInteractiveMode;
    void *ReturnFromMain;
    void *GetPeerRoutine;
    void *GetChildRoutine;
    void *GetParentRoutine;
    void *GetDataRoutine;
    void *GetComponentRoutine;
    void *Reserved1;
    void *Reserved2;
} ARC_BOOT_VECTOR;

typedef struct {
    uint32_t Signature; /* 'ARC\0' */
    uint32_t Length;
    uint16_t VersionMajor;
    uint16_t VersionMinor;
    uint16_t Revision;
    uint16_t Reserved;
    ARC_IO_VECTOR *Io;
    ARC_BOOT_VECTOR *Boot;
    ARC_CONFIG_VECTOR *Config;
    void *Dbg;
    void *Display;
    void *Cache; /* ArcFlushAllCaches */
    void *Time;
    void *Eisa;
    void *ReservedVectors[10];
    void *VendorVectors[20];
} ARC_FIRMWARE_VECTOR;

typedef struct {
    uint32_t Signature; /* 'MPS\0' or ARC-defined; we use common value */
    uint32_t Length;
    uint16_t VersionMajor;
    uint16_t VersionMinor;
    uint16_t Revision;
    uint16_t Reserved;
    void *RestartBlock;
    void *DebugBlock;
    void *Generation;
    void *FirmwarePermanent; /* we reuse for block pointer */
    ARC_FIRMWARE_VECTOR *FirmwareVector;
    void *VendorVector;
} ARC_SYSTEM_PARAMETER_BLOCK;

/* Global ARC state */
extern ARC_SYSTEM_PARAMETER_BLOCK *ArcSystemBlock;
extern ARC_FIRMWARE_VECTOR ArcFwVector;

void arc_init(void);
void arc_set_default_environment(void);

ARC_STATUS arc_open(const char *path, ARC_OPEN_MODE mode, uint32_t *fileId);
ARC_STATUS arc_close(uint32_t fileId);
ARC_STATUS arc_read(uint32_t fileId, void *buf, uint32_t len, uint32_t *count);
ARC_STATUS arc_write(uint32_t fileId, const void *buf, uint32_t len, uint32_t *count);
ARC_STATUS arc_seek(uint32_t fileId, uint64_t *pos, uint32_t mode);
ARC_STATUS arc_get_read_status(uint32_t fileId);
ARC_STATUS arc_get_file_information(uint32_t fileId, ARC_FILE_INFORMATION *info);
ARC_STATUS arc_get_environment(const char *name, char *value, uint32_t len);
ARC_STATUS arc_set_environment(const char *name, const char *value);
ARC_MEMORY_DESCRIPTOR *arc_get_memory_descriptor(ARC_MEMORY_DESCRIPTOR *desc);
ARC_COMPONENT *arc_get_child(ARC_COMPONENT *component);
ARC_COMPONENT *arc_get_peer(ARC_COMPONENT *component);
ARC_COMPONENT *arc_get_parent(ARC_COMPONENT *component);
ARC_COMPONENT *arc_get_component(const char *path);

#endif /* LIBERNT_OFW_ARC_H */
