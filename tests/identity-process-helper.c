/* Helper process for application-identity-test: stays alive, whatever name
 * it is copied to and whatever arguments it is given, until it is killed.
 * A copy of the system sleep cannot do this on Ubuntu 26.10: sleep there is
 * the rust-coreutils multi-call binary, which selects the utility from
 * argv[0] and exits at once ("unknown program") under any other name. */
#include <unistd.h>
int main(void)
{
    for (;;) pause();
}
