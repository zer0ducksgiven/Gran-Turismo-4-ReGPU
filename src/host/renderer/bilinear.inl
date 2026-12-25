struct BilinearTaps { float2 base, weight; };
BilinearTaps Bilinear(float2 f)
{
    // Round down once in sixteenths. Biasing the base in whole texels instead
    // chose the next pair early, with a weight of -1/16 at thin cut-out edges.
    precise float2 at = floor(f * 16.0 + 1.0 / 64.0) / 16.0;
    float2 base = floor(at);
    BilinearTaps taps = { base, at - base };
    return taps;
}
