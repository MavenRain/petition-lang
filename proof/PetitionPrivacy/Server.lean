import PetitionPrivacy.Sharing

namespace PetitionPrivacy.Sharing

inductive Server where
  | first
  | second

variable {w : Nat}

/-- A fixed server sees one of the two shares of the one-hot vector. -/
def share (i : Row) : Server → Permutation Query
  | .first => Reindex.identity Query
  | .second => xorMask (select i)

def serverView (s : Server) (t : Table w) (i : Row) (q : Query) : Query × BitVec w :=
  let own := (share i s).forward q
  (own, answer t own)

def simulateServer (t : Table w) (q : Query) : Query × BitVec w :=
  (q, answer t q)

/-- A single server learns no output or selector from its local view. -/
def serverCoupling (s : Server) (t : Table w) (i : Row) :
    Coupling (serverView s t i) (simulateServer t) :=
  ⟨share i s, fun (_q : Query) => rfl⟩

abbrev Coalition (w : Nat) := Query × BitVec w × BitVec w

/-- A recipient and one server can pool that server's query and both
ordered answers. Their view does not contain the other query. -/
def together (s : Server) (t : Table w) (i : Row) (q : Query) : Coalition w :=
  ((share i s).forward q, replies t i q)

def simulateTogether (s : Server) (t : Table w) (y : BitVec w) (q : Query) :
    Coalition w :=
  let own := answer t q
  match s with
  | .first => (q, own, own ^^^ y)
  | .second => (q, own ^^^ y, own)

private theorem recoverRight (a b y : BitVec w) (h : a ^^^ b = y) :
    b = a ^^^ y :=
  (xorTwice a b).symm.trans (congrArg (a ^^^ ·) h)

def togetherCoupling (s : Server) (t : Table w) (i : Row) :
    Coupling (together s t i) (simulateTogether s t (t i)) where
  coins := share i s
  agrees q :=
    let a := (replies t i q).1
    let b := (replies t i q).2
    let h : a ^^^ b = t i := recovery t i q
    match s with
    | .first => Prod.ext rfl (Prod.ext rfl (recoverRight a b (t i) h))
    | .second => Prod.ext rfl (Prod.ext
        (recoverRight b a (t i) ((BitVec.xor_comm b a).trans h)) rfl)

def recipientCoupling (t : Table w) (i : Row) :
    Coupling (replies t i) (Prod.snd ∘ simulateTogether .first t (t i)) :=
  (togetherCoupling .first t i).post Prod.snd

/-- With both queries the selector is uniquely determined. This is
the explicit boundary of the noncollusion assumption. -/
theorem bothShares (i : Row) (q : Query) :
    (share i .first).forward q ^^^ (share i .second).forward q = select i :=
  (congrArg (q ^^^ ·) (BitVec.xor_comm (select i) q)).trans (xorTwice q (select i))

end PetitionPrivacy.Sharing
