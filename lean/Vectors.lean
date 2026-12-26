import EpubProofs
open EpubProofs

/-- Same deterministic stream as the C++ test: xorshift32 seeded 0x9E3779B9 + n. -/
def inputBytes (n : Nat) : List (BitVec 8) := Id.run do
  let mut x : UInt32 := 0x9E3779B9 + n.toUInt32
  let mut out : List (BitVec 8) := []
  for _ in [0:n] do
    x := x ^^^ (x <<< 13)
    x := x ^^^ (x >>> 17)
    x := x ^^^ (x <<< 5)
    out := out ++ [BitVec.ofNat 8 (x &&& 0xFF).toNat]
  return out

def hex8 (v : BitVec 32) : String :=
  let d := "0123456789abcdef".toList
  String.ofList ((List.range 8).reverse.map fun i => d.getD ((v.toNat >>> (4 * i)) % 16) '0')

def main : IO Unit := do
  for n in [0:301] do
    IO.println s!"{n} {hex8 (crc32 (inputBytes n))}"
