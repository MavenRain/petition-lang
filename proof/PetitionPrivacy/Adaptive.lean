import PetitionPrivacy.Server

/-!
Adaptive composition with a fixed, passive observer. The public
schedule replaces each request by its allowed disclosure. This leaves
the branch chosen by the already observed view unchanged.
-/

namespace PetitionPrivacy.Sharing

def Coins : Nat → Type
  | 0 => Unit
  | n + 1 => Query × Coins n

/-- The count is an upper bound. On an early stop ignore unused coins. -/
inductive Schedule (I V : Type) : Nat → Type where
  | stop {n : Nat} : Schedule I V n
  | ask {n : Nat} (input : I) (next : V → Schedule I V n) : Schedule I V (n + 1)

namespace Schedule

variable {I P V : Type} {n : Nat}

def erase (release : I → P) : {n : Nat} → Schedule I V n → Schedule P V n
  | _n, .stop => .stop
  | _n + 1, .ask i k => .ask (release i) (fun v => (k v).erase release)

def run (send : I → Query → V) : {n : Nat} → Schedule I V n → Coins n → List V
  | _n, .stop, (_coins : Coins _n) => []
  | _n + 1, .ask i k, coins =>
    let v := send i coins.1
    v :: (k v).run send coins.2

/-- Each output transcript has a bijection of the complete tapes that
produce it. The permutation of future coins may depend on past answers. -/
def adaptive (release : I → P) (send : I → Query → V) (sim : P → Query → V)
    (step : ∀ i, Coupling (send i) (sim (release i))) :
    {n : Nat} → (a : Schedule I V n) →
    Coupling (a.run send) ((a.erase release).run sim)
  | n, .stop => ⟨Reindex.identity (Coins n), fun (_x : Coins n) => rfl⟩
  | _n + 1, .ask i k =>
    let later := fun q => adaptive release send sim step (k (send i q))
    ⟨(step i).coins.triangular (fun q => (later q).coins),
     fun t =>
       let tail := (later t.1).coins.forward t.2
       (congrArg (List.cons (send i t.1)) ((later t.1).agrees t.2)).trans
         (congrArg (fun v => v :: ((k v).erase release).run sim tail)
           ((step i).agrees t.1))⟩

end Schedule

/-- The table is public. Validation against the occupied rows and the
agreed program is an input requirement. -/
structure Request (w : Nat) where
  table : Table w
  row : Row

variable {n w : Nat}

def Request.disclose (r : Request w) : Table w × BitVec w :=
  (r.table, r.table r.row)

/-- For a server, keep only the public table at each history. -/
def privateQueries (s : Server)
    (a : Schedule (Request w) (Query × BitVec w) n) :
    Coupling (a.run (fun r => serverView s r.table r.row))
      ((a.erase Request.table).run simulateServer) :=
  Schedule.adaptive Request.table (fun r => serverView s r.table r.row)
    simulateServer (fun r => serverCoupling s r.table r.row) a

/-- For a server and the recipient, keep the table and authorized result. -/
def privateDisclosures (s : Server)
    (a : Schedule (Request w) (Coalition w) n) :
    Coupling (a.run (fun r => together s r.table r.row))
      ((a.erase Request.disclose).run (fun d => simulateTogether s d.1 d.2)) :=
  Schedule.adaptive Request.disclose (fun r => together s r.table r.row)
    (fun d => simulateTogether s d.1 d.2) (fun r => togetherCoupling s r.table r.row) a

/-- For the recipient alone, keep the table and authorized result. -/
def privateReplies
    (a : Schedule (Request w) (BitVec w × BitVec w) n) :
    Coupling (a.run (fun r => replies r.table r.row))
      ((a.erase Request.disclose).run (fun d => Prod.snd ∘ simulateTogether .first d.1 d.2)) :=
  Schedule.adaptive Request.disclose (fun r => replies r.table r.row)
    (fun d => Prod.snd ∘ simulateTogether .first d.1 d.2)
    (fun r => recipientCoupling r.table r.row) a

/-- For any event, pair exactly the tapes where the server observes it.
Even the two sequences of selected outputs may differ. -/
def sameTables (s : Server) (a b : Schedule (Request w) (Query × BitVec w) n)
    (same : a.erase Request.table = b.erase Request.table)
    (accept : List (Query × BitVec w) → Prop) :
    Reindex {t // accept (a.run (fun r => serverView s r.table r.row) t)}
            {t // accept (b.run (fun r => serverView s r.table r.row) t)} :=
  ((privateQueries s a).through (privateQueries s b)
    (congrArg (fun tree => tree.run simulateServer) same)).event accept

/-- For the joint view the two schedules must also disclose the same
authorized output at each public history. -/
def sameDisclosures (s : Server) (a b : Schedule (Request w) (Coalition w) n)
    (same : a.erase Request.disclose = b.erase Request.disclose)
    (accept : List (Coalition w) → Prop) :
    Reindex {t // accept (a.run (fun r => together s r.table r.row) t)}
            {t // accept (b.run (fun r => together s r.table r.row) t)} :=
  ((privateDisclosures s a).through (privateDisclosures s b)
    (congrArg (fun tree => tree.run (fun d => simulateTogether s d.1 d.2)) same)).event accept

/-- For the recipient alone, the two schedules must disclose the same
authorized output at each public history. -/
def sameReplies (a b : Schedule (Request w) (BitVec w × BitVec w) n)
    (same : a.erase Request.disclose = b.erase Request.disclose)
    (accept : List (BitVec w × BitVec w) → Prop) :
    Reindex {t // accept (a.run (fun r => replies r.table r.row) t)}
            {t // accept (b.run (fun r => replies r.table r.row) t)} :=
  ((privateReplies a).through (privateReplies b)
    (congrArg (fun tree => tree.run (fun d => Prod.snd ∘ simulateTogether .first d.1 d.2)) same)).event accept

/-- A request whose payload width may vary from step to step (for example,
mixing 512-bit exact results and 1-bit predicates). The width stays public
in both the table and disclosure erasures. -/
structure AnyRequest where
  width : Nat
  table : Table width
  row : Row

abbrev PublicTable := Sigma Table
abbrev PublicDisclosure := Sigma (fun w => Table w × BitVec w)
abbrev ServerView := Sigma (fun w => Query × BitVec w)
abbrev CoalitionView := Sigma Coalition
abbrev RecipientView := Sigma (fun w => BitVec w × BitVec w)

def AnyRequest.publicTable (r : AnyRequest) : PublicTable :=
  ⟨r.width, r.table⟩

def AnyRequest.disclose (r : AnyRequest) : PublicDisclosure :=
  ⟨r.width, (r.table, r.table r.row)⟩

def privateAnyQueries (s : Server)
    (a : Schedule AnyRequest ServerView n) :
    Coupling (a.run (fun r q => ⟨r.width, serverView s r.table r.row q⟩))
      ((a.erase AnyRequest.publicTable).run (fun p q => ⟨p.1, simulateServer p.2 q⟩)) :=
  Schedule.adaptive AnyRequest.publicTable
    (fun r q => ⟨r.width, serverView s r.table r.row q⟩)
    (fun p q => ⟨p.1, simulateServer p.2 q⟩)
    (fun r => (serverCoupling s r.table r.row).post (fun v => (⟨r.width, v⟩ : ServerView))) a

def privateAnyDisclosures (s : Server)
    (a : Schedule AnyRequest CoalitionView n) :
    Coupling (a.run (fun r q => ⟨r.width, together s r.table r.row q⟩))
      ((a.erase AnyRequest.disclose).run (fun d q => ⟨d.1, simulateTogether s d.2.1 d.2.2 q⟩)) :=
  Schedule.adaptive AnyRequest.disclose
    (fun r q => ⟨r.width, together s r.table r.row q⟩)
    (fun d q => ⟨d.1, simulateTogether s d.2.1 d.2.2 q⟩)
    (fun r => (togetherCoupling s r.table r.row).post (fun v => (⟨r.width, v⟩ : CoalitionView))) a

def privateAnyReplies
    (a : Schedule AnyRequest RecipientView n) :
    Coupling (a.run (fun r q => ⟨r.width, replies r.table r.row q⟩))
      ((a.erase AnyRequest.disclose).run (fun d q => ⟨d.1, (simulateTogether .first d.2.1 d.2.2 q).2⟩)) :=
  Schedule.adaptive AnyRequest.disclose
    (fun r q => ⟨r.width, replies r.table r.row q⟩)
    (fun d q => ⟨d.1, (simulateTogether .first d.2.1 d.2.2 q).2⟩)
    (fun r => (recipientCoupling r.table r.row).post (fun v => (⟨r.width, v⟩ : RecipientView))) a

def sameAnyTables (s : Server) (a b : Schedule AnyRequest ServerView n)
    (same : a.erase AnyRequest.publicTable = b.erase AnyRequest.publicTable)
    (accept : List ServerView → Prop) :
    Reindex {t // accept (a.run (fun r q => ⟨r.width, serverView s r.table r.row q⟩) t)}
            {t // accept (b.run (fun r q => ⟨r.width, serverView s r.table r.row q⟩) t)} :=
  ((privateAnyQueries s a).through (privateAnyQueries s b)
    (congrArg (fun tree => tree.run (fun p q => ⟨p.1, simulateServer p.2 q⟩)) same)).event accept

def sameAnyDisclosures (s : Server) (a b : Schedule AnyRequest CoalitionView n)
    (same : a.erase AnyRequest.disclose = b.erase AnyRequest.disclose)
    (accept : List CoalitionView → Prop) :
    Reindex {t // accept (a.run (fun r q => ⟨r.width, together s r.table r.row q⟩) t)}
            {t // accept (b.run (fun r q => ⟨r.width, together s r.table r.row q⟩) t)} :=
  ((privateAnyDisclosures s a).through (privateAnyDisclosures s b)
    (congrArg (fun tree => tree.run (fun d q => ⟨d.1, simulateTogether s d.2.1 d.2.2 q⟩)) same)).event accept

def sameAnyReplies (a b : Schedule AnyRequest RecipientView n)
    (same : a.erase AnyRequest.disclose = b.erase AnyRequest.disclose)
    (accept : List RecipientView → Prop) :
    Reindex {t // accept (a.run (fun r q => ⟨r.width, replies r.table r.row q⟩) t)}
            {t // accept (b.run (fun r q => ⟨r.width, replies r.table r.row q⟩) t)} :=
  ((privateAnyReplies a).through (privateAnyReplies b)
    (congrArg (fun tree => tree.run (fun d q => ⟨d.1, (simulateTogether .first d.2.1 d.2.2 q).2⟩)) same)).event accept

end PetitionPrivacy.Sharing
