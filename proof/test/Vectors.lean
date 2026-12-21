import PetitionPrivacy.Record

/-! Complete hex samples from the same public fixtures as vectors.c. -/
open PetitionPrivacy.PTZ4

namespace Vectors

def patternSeed : Seed :=
  BitVec.ofNat 640 ((List.range 80).foldl (fun acc i => 256 * acc + (73*i + 59) % 256) 0)

def coordinate (i : Nat) := Fin.ofNat modulus (modulus - 1 - 101 * i)

def vector (m : Mode) : VectorAt m :=
  (fun c => coordinate c.val,
   fun l => (coordinate (m.columns + l.val), coordinate (m.columns + lanes + l.val)))

def key (m : Mode) : Key m := fun i => Fin.ofNat modulus (modulus - 1 - i.val)

def record (m : Mode) (r : Seed) : String :=
  match commitPoint (key m) (vector m) r with
  | none => "exhausted"
  | some (v, checksums) =>
    let fields := PetitionPrivacy.PTZ4.Domain.append (flatten v) checksums
    String.join ((List.finRange (width m + checks)).map fun i =>
      (BitVec.ofNat 32 (fields i).val).toHex)

#eval (Generator.identifier .input 0).toHex
#eval (Generator.identifier .result 0).toHex
#eval (Generator.point 0).toHex
#eval record .publicResult 0
#eval record .committed 0

#eval (Generator.identifier .input patternSeed).toHex
#eval (Generator.identifier .result patternSeed).toHex
#eval (Generator.point patternSeed).toHex
#eval record .publicResult patternSeed
#eval record .committed patternSeed

end Vectors
