// Distance to the adjacent chroma sample in a horizontal 4:2:2 pair.
float Chroma422Weight(uint pixel, uint location) {
    if (location != 0 && (location & 1) == 0) return 0.25;
    return (pixel & 1) ? 0.5 : 0.0;
}
uint Chroma422Neighbor(uint pixel, uint width) {
    const int pair = int(pixel / 2);
    return uint(clamp(pair + ((pixel & 1) ? 1 : -1), 0, int(width / 2) - 1));
}
