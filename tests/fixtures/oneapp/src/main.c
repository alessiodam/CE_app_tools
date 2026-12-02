#include <ti/screen.h>
#include <ti/vars.h>

int main(void)
{
  os_DelAppVar("ONEAPPX");
  os_ClrHome();
  os_PutStrFull("OneApp fixture");
  return 0;
}
