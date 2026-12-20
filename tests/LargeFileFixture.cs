using System;
using System.IO;
using System.Collections.Generic;

public static class LargeFileFixture {
    public const int BlockSize = 1024 * 1024;
    public static byte[] Pattern() {
        byte[] block = new byte[BlockSize];
        for (int i = 0; i < block.Length; i++) block[i] = (byte)(i % 251);
        return block;
    }
    public static void Create(string path, long length, long[] offsets, byte[][] values) {
        byte[] block = Pattern();
        using (FileStream file = new FileStream(path, FileMode.CreateNew, FileAccess.Write, FileShare.None, BlockSize)) {
            for (long position = 0; position < length; position += block.Length)
                file.Write(block, 0, (int)Math.Min(block.Length, length - position));
            for (int i = 0; i < offsets.Length; i++) { file.Position = offsets[i]; file.Write(values[i], 0, values[i].Length); }
            file.Flush(true);
        }
    }
    public static string Verify(string path, long length, long[] offsets, byte[][] values) {
        byte[] pattern = Pattern(), expected = new byte[BlockSize], actual = new byte[BlockSize];
        using (FileStream file = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.Read)) {
            if (file.Length != length) throw new Exception("Length mismatch: " + file.Length + " != " + length);
            for (long position = 0; position < length; position += BlockSize) {
                int count = (int)Math.Min(BlockSize, length - position);
                Buffer.BlockCopy(pattern, 0, expected, 0, count);
                for (int i = 0; i < offsets.Length; i++) {
                    long begin = Math.Max(position, offsets[i]), end = Math.Min(position + count, offsets[i] + values[i].Length);
                    if (end > begin) Buffer.BlockCopy(values[i], (int)(begin - offsets[i]), expected, (int)(begin - position), (int)(end - begin));
                }
                int read = 0;
                while (read < count) { int n = file.Read(actual, read, count - read); if (n == 0) throw new Exception("Unexpected EOF"); read += n; }
                for (int i = 0; i < count; i++) if (actual[i] != expected[i])
                    throw new Exception(String.Format("Mismatch at 0x{0:X}: actual {1:X2}, expected {2:X2}", position + i, actual[i], expected[i]));
            }
        }
        return "PASS: all " + length + " bytes match expected fixture and edits";
    }
}
