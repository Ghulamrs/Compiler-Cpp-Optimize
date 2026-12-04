// -O2 marks a local object's address with the object's bytes (cpp11 1.88), so that the pipeliner tells three local
// arrays apart where it cannot bound their indices: C[i][j] = sum of A[i][k] * B[k][j] overlaps the turns of j once
// the store to C is known not to meet the loads from A and B. What must still be ordered is ordered: accesses to one
// array (a value carried through memory from one turn to the next), and a constant subscript - an operand of the frame
// itself, no object's - against a computed one into the same array.
#include <cstdio>

int main() {
    int A[4][4], B[4][4], C[4][4];
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j) { A[i][j] = i + 2 * j - 3; B[i][j] = 3 * i - j + 1; }
    unsigned check = 0;
    for (int r = 0; r < 40; ++r) {
        for (int i = 0; i < 4; ++i)
            for (int j = 0; j < 4; ++j) {
                int s = 0;
                for (int k = 0; k < 4; ++k) s += A[i][k] * B[k][j];
                C[i][j] = s;
            }
        A[r & 3][(r >> 2) & 3] = C[(r >> 1) & 3][r & 3] % 97;
        for (int i = 0; i < 4; ++i) for (int j = 0; j < 4; ++j) check = check * 31u + static_cast<unsigned>(C[i][j]);
    }
    std::printf("%u %d %d\n", check, C[0][0], C[3][3]);

    int v[64];
    for (int i = 0; i < 64; ++i) v[i] = i;
    for (int i = 2; i < 64; ++i) v[i] = v[i - 1] + v[i - 2] % 7;
    std::printf("%d %d\n", v[40], v[63]);

    int w[8] = { 0 };
    for (int i = 1; i < 8; ++i) { w[i] = i * 3; w[0] += w[i]; }
    int u[8], x[8];
    for (int i = 0; i < 8; ++i) { u[i] = i; x[i] = 0; }
    for (int i = 0; i < 7; ++i) { x[i + 1] = u[i] + x[i]; u[i + 1] += x[i]; }
    std::printf("%d %d %d %d\n", w[0], w[7], x[7], u[7]);
    return 0;
}
