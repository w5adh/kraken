/* Digital squelch codes, as the radio numbers them: 1 to 105, then the same ones inverted. */
#include "ui.h"

static const uint16_t codes[105] = {     /* octal, in the order the radio numbers them */
    023, 025, 026, 031, 032, 036, 043, 047, 051, 053, 054, 065, 071, 072, 073, 074, 0114, 0115, 0116, 0122, 0125,
    0131, 0132, 0134, 0143, 0145, 0152, 0155, 0156, 0162, 0165, 0172, 0174, 0205, 0212, 0223, 0225, 0226, 0243, 0244,
    0245, 0246, 0251, 0252, 0255, 0261, 0263, 0265, 0266, 0271, 0274, 0306, 0311, 0315, 0325, 0331, 0332, 0343, 0346,
    0351, 0356, 0364, 0365, 0371, 0411, 0412, 0413, 0423, 0431, 0432, 0445, 0446, 0452, 0454, 0455, 0462, 0464, 0465,
    0466, 0503, 0506, 0516, 0523, 0526, 0532, 0546, 0565, 0606, 0612, 0624, 0627, 0631, 0632, 0645, 0654, 0662, 0664,
    0703, 0712, 0723, 0731, 0732, 0734, 0743, 0754
};

uint32_t dcs_word(unsigned n)
{
    int inverted = n > 105;
    unsigned i = inverted ? n - 106 : n - 1;
    if (i > 104) return 0;
    uint32_t d = codes[i] | 0x800u, w = d;
    for (int k = 0; k < 12; k++) {
        w <<= 1;
        if (w & 0x1000) w ^= 0x08EA;
    }
    w = d | (w & 0xFFE) << 11;
    return inverted ? w ^ 0x7FFFFF : w;
}

int dcs_code(unsigned n)                                  /* the code itself, to be shown in octal */
{
    return n < 1 || n > 210 ? 0 : codes[(n - 1) % 105];
}
