#include "shuffle/player.h"
#include "player_fixture.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
    assert(playback_fixture_test()==0);
    puts("PCM playback pipeline: backpressure, EOF and sink failure passed");
    return 0;
}
