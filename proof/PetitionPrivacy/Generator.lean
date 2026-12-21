import PetitionPrivacy.Profile

/-!
An executable definition of the three fixed PTZ4 sample functions.
Lanes are little-endian. A byte string represented by a BitVec has
the first transmitted byte at the most significant end. See FIPS 202,
sections 3 through 5, for the permutation and sponge conventions.
-/

namespace PetitionPrivacy.PTZ4

inductive Role where
  | input
  | result

abbrev PointString := BitVec (2688 * 8)

namespace Generator

abbrev Word := BitVec 64
abbrev Axis := Fin 5
abbrev State := Vector (Vector Word 5) 5

def tabulate (f : Axis → Axis → Word) : State :=
  Vector.ofFn fun y => Vector.ofFn fun x => f x y

def lane (a : State) (x y : Axis) : Word := (a.get y).get x

private def rho : Vector (Vector Nat 5) 5 :=
  #v[#v[0, 1, 62, 28, 27], #v[36, 44, 6, 55, 20], #v[3, 10, 43, 25, 39],
     #v[41, 45, 15, 21, 8], #v[18, 2, 61, 56, 14]]

def round (a : State) (rc : Word) : State :=
  let parity : Vector Word 5 := Vector.ofFn fun x =>
    lane a x 0 ^^^ lane a x 1 ^^^ lane a x 2 ^^^ lane a x 3 ^^^ lane a x 4
  let delta : Vector Word 5 := Vector.ofFn fun x =>
    parity.get (x + 4) ^^^ (parity.get (x + 1)).rotateLeft 1
  let b := tabulate fun x y =>
    let u := x + 3 * y
    (lane a u x ^^^ delta.get u).rotateLeft ((rho.get x).get u)
  tabulate fun x y =>
    let word := lane b x y ^^^ (~~~(lane b (x + 1) y) &&& lane b (x + 2) y)
    if x = 0 ∧ y = 0 then word ^^^ rc else word

private def constants : Vector Word 24 :=
  #v[0x0000000000000001, 0x0000000000008082, 0x800000000000808a, 0x8000000080008000,
     0x000000000000808b, 0x0000000080000001, 0x8000000080008081, 0x8000000000008009,
     0x000000000000008a, 0x0000000000000088, 0x0000000080008009, 0x000000008000000a,
     0x000000008000808b, 0x800000000000008b, 0x8000000000008089, 0x8000000000008003,
     0x8000000000008002, 0x8000000000000080, 0x000000000000800a, 0x800000008000000a,
     0x8000000080008081, 0x8000000000008080, 0x0000000080000001, 0x8000000080008008]

def permute (s : State) := constants.foldl round s

private def seedWord (r : Seed) (i : Nat) : Word :=
  BitVec.ofNat 64 ((List.range 8).foldl (fun v j =>
    let byte := (r.toNat >>> (8 * (79 - (8 * i + j)))) % 256
    v + (byte <<< (8 * j))) 0)

def initial (header : Word) (r : Seed) : State :=
  tabulate fun x y =>
    let i := 5 * y.val + x.val
    if i = 0 then header
    else if i ≤ 10 then seedWord r (i - 1)
    else if i = 11 then 1
    else if i = 13 then 0x8000000000000000
    else 0

private def appendRate (s : State) (acc : Nat) : Nat :=
  (List.range 112).foldl (fun v i =>
    let j := i / 8
    let word := lane s (Fin.ofNat 5 j) (Fin.ofNat 5 (j / 5))
    256 * v + ((word.toNat >>> (8 * (i % 8))) % 256)) acc

private def squeeze : Nat → State → Nat → Nat
  | 0, _s, acc => acc
  | n + 1, s, acc =>
    let next := permute s
    squeeze n next (appendRate next acc)

/-- Bytes PTZ, version 4, purpose, 80, then the two-byte output length.
The first permutation absorbs the one padded block. -/
def header : Role → Word
  | .input => 0xe0005001045a5450
  | .result => 0xe0005002045a5450

def identifier (d : Role) (r : Seed) : Identifier :=
  BitVec.ofNat (224 * 8) (squeeze 2 (initial (header d) r) 0)

def point (r : Seed) : PointString :=
  BitVec.ofNat (2688 * 8) (squeeze 24 (initial 0x800a5003045a5450 r) 0)

end Generator
end PetitionPrivacy.PTZ4
