inline void loop_body(const uint8_t* matrixA, uint8_t* temp1, uint8_t* temp2, const uint8_t* matrixB_ptr,
                      const uint8_t* matrixC_ptr, uint8_t* output_ptr) {
    using namespace vu0;

    // ====================
    // PHASE 1: Matrix A × Matrix B (4 column vectors)
    // ====================

    // Load matrix A rows (already loaded in vf14-17 by loop setup, using a0)
    vec4f vf14 = load(matrixA + 0);   // Loaded before loop
    vec4f vf15 = load(matrixA + 16);  // Loaded before loop
    vec4f vf16 = load(matrixA + 32);  // lqc2 vf16,32(a0)
    vec4f vf17 = load(matrixA + 48);  // lqc2 vf17,48(a0)

    // Load matrix B columns (4 vec4s = 64 bytes)
    vec4f vf24 = load(matrixB_ptr + 0);  // lqc2 vf24,0(s2)
    vec4f vf25 = load(matrixB_ptr + 16);
    vec4f vf26 = load(matrixB_ptr + 32);
    vec4f vf27 = load(matrixB_ptr + 48);

    // Multiply each column by matrix A (4 mat4×vec4 operations)
    // Lines 402700e8-0f4: vf24 = matA × vf24
    vec4f ACC = vmulabc_x(vf14, vf24);
    ACC = vmaddabc_y(ACC, vf15, vf24);
    ACC = vmaddabc_z(ACC, vf16, vf24);
    vf24 = vmaddbc_w(ACC, vf17, vf24);

    // Lines 402700f8-104: vf25 = matA × vf25
    ACC = vmulabc_x(vf14, vf25);
    ACC = vmaddabc_y(ACC, vf15, vf25);
    ACC = vmaddabc_z(ACC, vf16, vf25);
    vf25 = vmaddbc_w(ACC, vf17, vf25);

    // Lines 40270108-114: vf26 = matA × vf26
    ACC = vmulabc_x(vf14, vf26);
    ACC = vmaddabc_y(ACC, vf15, vf26);
    ACC = vmaddabc_z(ACC, vf16, vf26);
    vf26 = vmaddbc_w(ACC, vf17, vf26);

    // Lines 40270118-124: vf27 = matA × vf27
    ACC = vmulabc_x(vf14, vf27);
    ACC = vmaddabc_y(ACC, vf15, vf27);
    ACC = vmaddabc_z(ACC, vf16, vf27);
    vf27 = vmaddbc_w(ACC, vf17, vf27);

    // Store result to temp1 (v1)
    store(temp1 + 0, vf24);
    store(temp1 + 16, vf25);
    store(temp1 + 32, vf26);
    store(temp1 + 48, vf27);

    // ====================
    // PHASE 2: Transpose matrix C
    // ====================

    // Lines 40270138-198: Same transpose pattern as GetTargetLocalDir
    // Load matrix C from s4, transpose it, store to temp2 (v0)
    vec4f matC_row0 = load(matrixC_ptr + 0);
    vec4f matC_row1 = load(matrixC_ptr + 16);
    vec4f matC_row2 = load(matrixC_ptr + 32);

    vec4f col0 = {matC_row0.x, matC_row1.x, matC_row2.x, 0.0f};
    vec4f col1 = {matC_row0.y, matC_row1.y, matC_row2.y, 0.0f};
    vec4f col2 = {matC_row0.z, matC_row1.z, matC_row2.z, 0.0f};
    vec4f col3 = {0.0f, 0.0f, 0.0f, 1.0f};  // lines 40270194-198

    store(temp2 + 0, col0);
    store(temp2 + 16, col1);
    store(temp2 + 32, col2);
    store(temp2 + 48, col3);

    // ====================
    // PHASE 3: Transposed matrix C × (A×B result)
    // ====================

    // Load transposed matrix C from temp2
    vf14 = load(temp2 + 0);
    vf15 = load(temp2 + 16);
    vf16 = load(temp2 + 32);
    vf17 = load(temp2 + 48);

    // Load A×B result from temp1
    vf24 = load(temp1 + 0);
    vf25 = load(temp1 + 16);
    vf26 = load(temp1 + 32);
    vf27 = load(temp1 + 48);

    // Multiply: transpose(C) × (A×B)
    ACC = vmulabc_x(vf14, vf24);
    ACC = vmaddabc_y(ACC, vf15, vf24);
    ACC = vmaddabc_z(ACC, vf16, vf24);
    vf24 = vmaddbc_w(ACC, vf17, vf24);

    ACC = vmulabc_x(vf14, vf25);
    ACC = vmaddabc_y(ACC, vf15, vf25);
    ACC = vmaddabc_z(ACC, vf16, vf25);
    vf25 = vmaddbc_w(ACC, vf17, vf25);

    ACC = vmulabc_x(vf14, vf26);
    ACC = vmaddabc_y(ACC, vf15, vf26);
    ACC = vmaddabc_z(ACC, vf16, vf26);
    vf26 = vmaddbc_w(ACC, vf17, vf26);

    ACC = vmulabc_x(vf14, vf27);
    ACC = vmaddabc_y(ACC, vf15, vf27);
    ACC = vmaddabc_z(ACC, vf16, vf27);
    vf27 = vmaddbc_w(ACC, vf17, vf27);

    // Store final result to output (s5)
    store(output_ptr + 0, vf24);
    store(output_ptr + 16, vf25);
    store(output_ptr + 32, vf26);
    store(output_ptr + 48, vf27);

    // NOTE: Loop management happens at 4027021c-4027022c (not shown here):
    //   s1 counter decrement, pointer advances (+64 bytes each),
    //   branch back to loop start if s1 != a1
}
