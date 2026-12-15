#include <xc.h>
#include "config.h"
#include "gripper.h"

void main(void)
{
  gripperInit();

  while (1)
  {
    gripperUpdate();
  }
}
