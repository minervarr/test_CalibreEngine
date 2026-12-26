/-
  EpubProofs -- a Lean 4 model of what epub_engine does with character data:
    * `append_utf8`    (src/core/encoding.cpp)  UTF-8 encoder, used by every decoder
    * `decode_utf16`   (src/core/encoding.cpp)  surrogate-pair combination
    * `windows_1252_codepoint`, `decode_latin1`
    * CRC-32 (`ce::crc32` in src/core/crc32.cpp is a thin wrapper around zlib-ng)

  PROVED: statements about the model, with bit-vectors of the C++ widths.
  NOT PROVED: that the C++ equals the model. tests/unit/encoding_math_test.cc runs the real
  `ce::decode_text` and `ce::crc32` on the inputs listed by Vectors.lean and on the whole code-point range.
-/
import Std.Tactic.BVDecide

namespace EpubProofs

/-! ## UTF-8 -/

/-- The four branches of `append_utf8`, as (lead, continuation bytes). -/
def enc1 (c : BitVec 32) : BitVec 8 := c.truncate 8
def enc2 (c : BitVec 32) : BitVec 8 × BitVec 8 :=
  ((0xC0 : BitVec 32) ||| (c >>> 6)).truncate 8 |> fun a => (a, ((0x80 : BitVec 32) ||| (c &&& 0x3F)).truncate 8)
def enc3 (c : BitVec 32) : BitVec 8 × BitVec 8 × BitVec 8 :=
  (((0xE0 : BitVec 32) ||| (c >>> 12)).truncate 8,
   ((0x80 : BitVec 32) ||| ((c >>> 6) &&& 0x3F)).truncate 8,
   ((0x80 : BitVec 32) ||| (c &&& 0x3F)).truncate 8)
def enc4 (c : BitVec 32) : BitVec 8 × BitVec 8 × BitVec 8 × BitVec 8 :=
  (((0xF0 : BitVec 32) ||| (c >>> 18)).truncate 8,
   ((0x80 : BitVec 32) ||| ((c >>> 12) &&& 0x3F)).truncate 8,
   ((0x80 : BitVec 32) ||| ((c >>> 6) &&& 0x3F)).truncate 8,
   ((0x80 : BitVec 32) ||| (c &&& 0x3F)).truncate 8)

/-- A standard UTF-8 decoder (RFC 3629), written independently of the encoder. -/
def dec2 (a b : BitVec 8) : BitVec 32 := ((a.zeroExtend 32 &&& 0x1F) <<< 6) ||| (b.zeroExtend 32 &&& 0x3F)
def dec3 (a b c : BitVec 8) : BitVec 32 :=
  ((a.zeroExtend 32 &&& 0x0F) <<< 12) ||| ((b.zeroExtend 32 &&& 0x3F) <<< 6) ||| (c.zeroExtend 32 &&& 0x3F)
def dec4 (a b c d : BitVec 8) : BitVec 32 :=
  ((a.zeroExtend 32 &&& 0x07) <<< 18) ||| ((b.zeroExtend 32 &&& 0x3F) <<< 12) |||
  ((c.zeroExtend 32 &&& 0x3F) <<< 6) ||| (d.zeroExtend 32 &&& 0x3F)

theorem utf8_1 (c : BitVec 32) (h : c ≤ 0x7F) : (enc1 c).zeroExtend 32 = c := by
  simp only [enc1]; bv_decide
theorem utf8_2 (c : BitVec 32) (h1 : 0x80 ≤ c) (h2 : c ≤ 0x7FF) :
    dec2 (enc2 c).1 (enc2 c).2 = c := by
  simp only [dec2, enc2]; bv_decide
theorem utf8_3 (c : BitVec 32) (h1 : 0x800 ≤ c) (h2 : c ≤ 0xFFFF) :
    dec3 (enc3 c).1 (enc3 c).2.1 (enc3 c).2.2 = c := by
  simp only [dec3, enc3]; bv_decide
theorem utf8_4 (c : BitVec 32) (h1 : 0x10000 ≤ c) (h2 : c ≤ 0x10FFFF) :
    dec4 (enc4 c).1 (enc4 c).2.1 (enc4 c).2.2.1 (enc4 c).2.2.2 = c := by
  simp only [dec4, enc4]; bv_decide

/-- Continuation bytes are always 10xxxxxx (0x80..0xBF): the output is never mistaken for a lead byte. -/
theorem utf8_cont (c : BitVec 32) :
    (((0x80 : BitVec 32) ||| (c &&& 0x3F)).truncate 8) &&& 0xC0 = 0x80 := by bv_decide

/-! ## UTF-16 surrogate pairs (`decode_utf16`) -/

/-- Split a supplementary code point into (high, low) surrogates. -/
def split16 (c : BitVec 32) : BitVec 32 × BitVec 32 :=
  let v := c - 0x10000
  (0xD800 + (v >>> 10), 0xDC00 + (v &&& 0x3FF))

/-- The combination used by the C++: `0x10000 + ((hi - 0xD800) << 10) + (lo - 0xDC00)`. -/
def join16 (hi lo : BitVec 32) : BitVec 32 := 0x10000 + ((hi - 0xD800) <<< 10) + (lo - 0xDC00)

theorem utf16_roundtrip (c : BitVec 32) (h1 : 0x10000 ≤ c) (h2 : c ≤ 0x10FFFF) :
    join16 (split16 c).1 (split16 c).2 = c := by
  simp only [join16, split16]; bv_decide

theorem utf16_ranges (c : BitVec 32) (h1 : 0x10000 ≤ c) (h2 : c ≤ 0x10FFFF) :
    0xD800 ≤ (split16 c).1 ∧ (split16 c).1 ≤ 0xDBFF ∧ 0xDC00 ≤ (split16 c).2 ∧ (split16 c).2 ≤ 0xDFFF := by
  simp only [split16]; bv_decide

/-- The C++ only calls `join16` after checking both ranges, so its result is always a valid
    supplementary code point (never past U+10FFFF). -/
theorem join16_in_range (hi lo : BitVec 32) (h1 : 0xD800 ≤ hi) (h2 : hi ≤ 0xDBFF)
    (h3 : 0xDC00 ≤ lo) (h4 : lo ≤ 0xDFFF) : 0x10000 ≤ join16 hi lo ∧ join16 hi lo ≤ 0x10FFFF := by
  simp only [join16]; bv_decide

/-! ## Windows-1252 -/

/-- Bytes 0x80..0x9F; 0xFFFD where the code page is undefined (the C++ table). -/
def cp1252High : List Nat :=
  [0x20ac, 0xfffd, 0x201a, 0x0192, 0x201e, 0x2026, 0x2020, 0x2021, 0x02c6, 0x2030, 0x0160,
   0x2039, 0x0152, 0xfffd, 0x017d, 0xfffd, 0xfffd, 0x2018, 0x2019, 0x201c, 0x201d, 0x2022,
   0x2013, 0x2014, 0x02dc, 0x2122, 0x0161, 0x203a, 0x0153, 0xfffd, 0x017e, 0x0178]
theorem cp1252High_len : cp1252High.length = 32 := by decide
/-- Exactly the five bytes the code page leaves undefined map to U+FFFD. -/
theorem cp1252_undefined :
    (List.range 32).filter (fun i => cp1252High.getD i 0 == 0xfffd) = [1, 13, 15, 16, 29] := by decide

/-! ## CRC-32 (IEEE 802.3, reflected, polynomial 0xEDB88320) -/

def poly : BitVec 32 := 0xEDB88320

/-- One shift step of the bitwise algorithm. -/
def step (c : BitVec 32) : BitVec 32 := if c.getLsbD 0 then (c >>> 1) ^^^ poly else c >>> 1

/-- The bitwise definition of the table entry for index n. -/
def tableEntry (n : BitVec 32) : BitVec 32 := step (step (step (step (step (step (step (step n)))))))

/-- Bitwise: fold a byte into the register, then 8 shift steps. -/
def bitwiseByte (crc : BitVec 32) (b : BitVec 8) : BitVec 32 :=
  tableEntry (crc ^^^ b.zeroExtend 32)

/-- Table-driven: `(crc >> 8) ^ T[(crc ^ b) & 0xFF]`. -/
def tableByte (crc : BitVec 32) (b : BitVec 8) : BitVec 32 :=
  (crc >>> 8) ^^^ tableEntry ((crc ^^^ b.zeroExtend 32) &&& 0xFF)

/-- The table-driven step equals the bitwise step for EVERY register value and byte. This is the
    identity behind every fast CRC (zlib-ng's slicing included, which applies it to several bytes). -/
theorem table_eq_bitwise (crc : BitVec 32) (b : BitVec 8) : tableByte crc b = bitwiseByte crc b := by
  simp only [tableByte, bitwiseByte, tableEntry, step]
  bv_decide

def crc32 (data : List (BitVec 8)) : BitVec 32 :=
  ~~~ (data.foldl (fun c b => bitwiseByte c b) 0xFFFFFFFF)

/-- The standard check value: CRC-32("123456789") = 0xCBF43926. -/
theorem crc32_check : crc32 ("123456789".toList.map (fun ch => BitVec.ofNat 8 ch.toNat)) = 0xCBF43926 := by
  decide +kernel

/-- Chunking: crc of a concatenation equals continuing the register (so `crc32(crc32(0,a), b)` works). -/
theorem crc32_append (a b : List (BitVec 8)) :
    a.foldl bitwiseByte 0xFFFFFFFF |> fun r => b.foldl bitwiseByte r = (a ++ b).foldl bitwiseByte 0xFFFFFFFF := by
  simp [List.foldl_append]


/-! ## GPU form of the Latin-1 decoder: output position by prefix count

  Sequential `decode_latin1` appends one or two bytes per input byte, so every write depends on how many bytes were
  written before. The GPU form removes the dependency: mark the high bytes (>= 0x80), take an inclusive prefix sum
  (a parallel scan), and write byte i at index i + H(i), H(i) = number of high bytes before i.
  PROVED (model of the output list): `prefix_length` and `total_length` (sizes), `inclusive_form` (the inclusive scan
  the GPU runs gives the exclusive count), and `write_at` (byte j of the encoding of input byte i is exactly element
  i + H(i) + j of the sequential output). NOT PROVED: that the shader or the C++ equals this model
  (tests/gpu_latin1_test.cpp compares them, bit for bit, on both GPUs).
-/
namespace Scan
/-- One Latin-1 byte as UTF-8 (the model of decode_latin1 in src/core/encoding.cpp:202-222). -/
def enc (b : Nat) : List Nat := if b < 128 then [b] else [0xC0 ||| (b / 64), 0x80 ||| (b % 64)]
def high (b : Nat) : Nat := if b < 128 then 0 else 1
/-- Sequential decode: concatenate the encoding of every byte. -/
def decode (l : List Nat) : List Nat := l.flatMap enc
/-- GPU form: exclusive prefix count of high bytes; the output position of byte i is i + H i. -/
def H (l : List Nat) (i : Nat) : Nat := ((l.take i).map high).sum

theorem enc_length (b : Nat) : (enc b).length = 1 + high b := by
  unfold enc high; split <;> simp

/-- THE formula: everything before byte i occupies i + H(i) output bytes, so byte i is written at that position. -/
theorem prefix_length (l : List Nat) (i : Nat) : (decode (l.take i)).length = min i l.length + H l i := by
  induction l generalizing i with
  | nil => simp [decode, H]
  | cons a t ih =>
    cases i with
    | zero => simp [decode, H]
    | succ i =>
      have h := ih i
      simp only [decode, H, List.take_succ_cons, List.flatMap_cons, List.length_append, List.map_cons, List.sum_cons, enc_length, List.length_cons] at h ⊢
      omega

/-- The total length is n + H(n): the buffer the GPU must allocate. -/
theorem total_length (l : List Nat) : (decode l).length = l.length + H l l.length := by
  have := prefix_length l l.length; simpa [decode] using this

/-- The scan the GPU runs is inclusive: pos i = i + incl i - high(b_i), equal to the exclusive form. -/
theorem inclusive_form (l : List Nat) (i : Nat) (h : i < l.length) :
    H l i = ((l.take (i+1)).map high).sum - high (l[i]) := by
  have : l.take (i+1) = l.take i ++ [l[i]] := by
    rw [List.take_add_one]; simp [List.getElem?_eq_getElem h]
  rw [this]
  simp only [H, List.map_append, List.sum_append, List.map_cons, List.map_nil, List.sum_cons, List.sum_nil]
  omega

/-- The scatter the GPU performs is the decode: the j-th output byte of input byte i sits at index i + H(i) + j. -/
theorem write_at (l : List Nat) (i : Nat) (h : i < l.length) (j : Nat) (hj : j < (enc l[i]).length) :
    (decode l)[i + H l i + j]? = some ((enc l[i])[j]) := by
  have hs : l = l.take i ++ l[i] :: l.drop (i+1) := by
    have := List.take_append_drop i l
    rw [List.drop_eq_getElem_cons h] at this; exact this.symm
  have hp := prefix_length l i
  have hmin : min i l.length = i := Nat.min_eq_left (Nat.le_of_lt h)
  have hd0 : ∀ (a b : List Nat) (x : Nat), decode (a ++ x :: b) = decode a ++ (enc x ++ decode b) := by
    intro a b x; simp [decode, List.flatMap_append]
  have hd : decode l = decode (l.take i) ++ (enc l[i] ++ decode (l.drop (i+1))) := by
    have := hd0 (l.take i) (l.drop (i+1)) l[i]
    rw [← hs] at this; exact this
  rw [hd, List.getElem?_append_right (by omega)]
  have : i + H l i + j - (decode (l.take i)).length = j := by omega
  rw [this, List.getElem?_append_left hj]
  simp [hj]


end Scan

end EpubProofs

#print axioms EpubProofs.utf8_4
#print axioms EpubProofs.table_eq_bitwise
#print axioms EpubProofs.crc32_check
#print axioms EpubProofs.Scan.write_at
#print axioms EpubProofs.Scan.total_length
