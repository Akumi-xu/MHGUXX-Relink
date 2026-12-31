// SPDX-License-Identifier: MulanPSL-2.0
#include <assert.h>
#include "../../lib/arc_order.h"

int main(void) {
    unsigned char data[174] = {'A','R','C',0,17,0,2};
    unsigned char *a = data+12, *b = a+80;
    memcpy(a, "pair", 5);
    memcpy(b, "pair", 5);
    a[64]=1; b[64]=2; a[68]=b[68]=1; a[76]=172; b[76]=173;
    RmArcLink edge = {{"pair",1},{"pair",2}};
    RmArcOrder out;
    assert(!rm_arc_order_v1(data, sizeof data, &edge, 1, &out));
    assert(out.state==RM_ARC_EARLY && out.required==0 && out.consumer==1);
    edge.required.type=2; edge.consumer.type=1;
    assert(!rm_arc_order_v1(data, sizeof data, &edge, 1, &out) && out.state==RM_ARC_LATE);
    edge.required.type=3;
    assert(!rm_arc_order_v1(data, sizeof data, &edge, 1, &out) && out.state==RM_ARC_MISSING);
    b[64]=1;
    assert(!rm_arc_order_v1(data, sizeof data, &edge, 1, &out) && out.state==RM_ARC_AMBIGUOUS);
    assert(rm_arc_order_v1(data, sizeof data-1, &edge, 1, &out)<0);
    a[76]=1;
    assert(rm_arc_order_v1(data, sizeof data, &edge, 1, &out)<0);
    assert(rm_arc_order_v1(data, 11, &edge, 1, &out)<0);
    assert(rm_arc_order_v1(data, sizeof data, NULL, 1, &out)<0);
    return 0;
}
