#pragma once
#include <stdlib.h>
#ifndef alloca
#define alloca(size) _alloca(size)
#endif
struct mallinfo { size_t arena,ordblks,smblks,hblks,hblkhd,usmblks,fsmblks,uordblks,fordblks,keepcost; };
struct mallinfo mallinfo(void);
void *memalign(size_t,size_t);
