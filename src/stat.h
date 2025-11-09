#define T_DIR  1   // Directory
#define T_FILE 2   // File
#define T_DEV  3   // Device
#define T_SYMLINK 4 //该标志可用于系统调用open（请注意，传递给open的标志使用位运算符OR，因此新标志不应与任何现有标志重叠）
//【表示将symbolic link文件视为普通文件打开】
struct stat {
    char type;  // Type of file
  char mode;  //����Ȩ��λ
  int dev;     // File system's disk device
  uint ino;    // Inode number
  short nlink; // Number of links to file
  uint size;   // Size of file in bytes
};
