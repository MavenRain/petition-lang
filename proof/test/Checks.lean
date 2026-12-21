import PetitionPrivacy

open PetitionPrivacy
/-- info: 'PetitionPrivacy.PTZ4.sameDisclosure192' depends on axioms: [propext, Classical.choice, Quot.sound] -/
#guard_msgs in
#print axioms PTZ4.sameDisclosure192

/-- info: 'PetitionPrivacy.PTZ4.privacy192' depends on axioms: [propext, Classical.choice, Quot.sound] -/
#guard_msgs in
#print axioms PTZ4.privacy192

/-- info: 'PetitionPrivacy.PTZ4.HonestRun.fixedIDs' depends on axioms: [propext, Quot.sound] -/
#guard_msgs in
#print axioms PTZ4.HonestRun.fixedIDs

/-- info: 'PetitionPrivacy.PTZ4.Honest.fixedIDs' depends on axioms: [propext, Quot.sound] -/
#guard_msgs in
#print axioms PTZ4.Honest.fixedIDs

/-- info: 'PetitionPrivacy.PTZ4.idealHostPrivacy' depends on axioms: [propext, Classical.choice, Quot.sound] -/
#guard_msgs in
#print axioms PTZ4.idealHostPrivacy

/-- info: 'PetitionPrivacy.PTZ4.Budget.nativeBound' depends on axioms: [propext] -/
#guard_msgs in
#print axioms PTZ4.Budget.nativeBound

/-- info: 'PetitionPrivacy.PTZ4.Witness.atCoset' depends on axioms: [propext, Quot.sound] -/
#guard_msgs in
#print axioms PTZ4.Witness.atCoset

/-- info: 'PetitionPrivacy.PTZ4.Grids.traceFixed' depends on axioms: [propext, Quot.sound] -/
#guard_msgs in
#print axioms PTZ4.Grids.traceFixed

/-- info: 'PetitionPrivacy.PTZ4.Grids.traceFree' depends on axioms: [propext, Quot.sound] -/
#guard_msgs in
#print axioms PTZ4.Grids.traceFree

/-- info: 'PetitionPrivacy.PTZ4.Domain.atFixed' depends on axioms: [propext, Quot.sound] -/
#guard_msgs in
#print axioms PTZ4.Domain.atFixed

/-- info: 'PetitionPrivacy.PTZ4.Domain.atFree' depends on axioms: [propext, Quot.sound] -/
#guard_msgs in
#print axioms PTZ4.Domain.atFree

/-- info: 'PetitionPrivacy.PTZ4.Domain.matchesHost' depends on axioms: [propext] -/
#guard_msgs in
#print axioms PTZ4.Domain.matchesHost

/-- info: 'PetitionPrivacy.PTZ4.Sampling.unbiased' depends on axioms: [propext] -/
#guard_msgs in
#print axioms PTZ4.Sampling.unbiased

/-- info: 'PetitionPrivacy.PTZ4.Sampling.exactCount' depends on axioms: [propext, Quot.sound] -/
#guard_msgs in
#print axioms PTZ4.Sampling.exactCount

/-- info: 'PetitionPrivacy.PTZ4.Sampling.dominates' does not depend on any axioms -/
#guard_msgs in
#print axioms PTZ4.Sampling.dominates

/-- info: 'PetitionPrivacy.PTZ4.OpenTest.exact' depends on axioms: [propext, Quot.sound] -/
#guard_msgs in
#print axioms PTZ4.OpenTest.exact

/-- info: 'PetitionPrivacy.Sharing.sameTables' depends on axioms: [propext, Quot.sound] -/
#guard_msgs in
#print axioms Sharing.sameTables

/-- info: 'PetitionPrivacy.Sharing.sameDisclosures' depends on axioms: [propext, Quot.sound] -/
#guard_msgs in
#print axioms Sharing.sameDisclosures

/-- info: 'PetitionPrivacy.Sharing.sameReplies' depends on axioms: [propext, Quot.sound] -/
#guard_msgs in
#print axioms Sharing.sameReplies

/-- info: 'PetitionPrivacy.Sharing.privateQueries' depends on axioms: [propext, Quot.sound] -/
#guard_msgs in
#print axioms Sharing.privateQueries

/-- info: 'PetitionPrivacy.Sharing.privateDisclosures' depends on axioms: [propext, Quot.sound] -/
#guard_msgs in
#print axioms Sharing.privateDisclosures

/-- info: 'PetitionPrivacy.Sharing.privateReplies' depends on axioms: [propext, Quot.sound] -/
#guard_msgs in
#print axioms Sharing.privateReplies

/-- info: 'PetitionPrivacy.Sharing.sameAnyTables' depends on axioms: [propext, Quot.sound] -/
#guard_msgs in
#print axioms Sharing.sameAnyTables

/-- info: 'PetitionPrivacy.Sharing.sameAnyDisclosures' depends on axioms: [propext, Quot.sound] -/
#guard_msgs in
#print axioms Sharing.sameAnyDisclosures

/-- info: 'PetitionPrivacy.Sharing.sameAnyReplies' depends on axioms: [propext, Quot.sound] -/
#guard_msgs in
#print axioms Sharing.sameAnyReplies

/-- info: 'PetitionPrivacy.Sharing.privateAnyQueries' depends on axioms: [propext, Quot.sound] -/
#guard_msgs in
#print axioms Sharing.privateAnyQueries

/-- info: 'PetitionPrivacy.Sharing.privateAnyDisclosures' depends on axioms: [propext, Quot.sound] -/
#guard_msgs in
#print axioms Sharing.privateAnyDisclosures

/-- info: 'PetitionPrivacy.Sharing.privateAnyReplies' depends on axioms: [propext, Quot.sound] -/
#guard_msgs in
#print axioms Sharing.privateAnyReplies

/-- info: 'PetitionPrivacy.Sharing.recovery' depends on axioms: [propext, Quot.sound] -/
#guard_msgs in
#print axioms Sharing.recovery

/-- info: 'PetitionPrivacy.Coupling.event' does not depend on any axioms -/
#guard_msgs in
#print axioms Coupling.event

namespace Checks

section
open PTZ4

example : (Field.shift 2013265920).forward 1 = 0 := rfl

def double : Scale := ⟨2, 1006632961, rfl⟩

example : double.times.backward 1 = 1006632961 := rfl

example : Sampling.failed 2 [.field, .nonzero] =
    (2 ^ 31 - modulus) * 2 ^ 31 + modulus * 2 ^ 27 := of_decide_eq_true rfl

#guard Sampling.refused [.nonzero] [2013265921, 0]
#guard !(Sampling.refused [.field, .nonzero] [2013265921, 0, 2013265920])
#guard Sampling.refused [.field, .nonzero] [2013265921, 2013265920, 0]
#guard !(Sampling.refused [.field, .field] [0, 7])
#guard Sampling.refused [.nonzero, .nonzero] [0, 7]

def fromTape : Sampling.Produces 5 [0, 7] :=
  ⟨[2013265921, 0, 2147483647, 7, 99], rfl, rfl⟩

def toTape := (Sampling.unbiased 5 [0, 7] [9, 2013265920] rfl).forward fromTape

#guard toTape.val == [2013265921, 9, 2147483647, 2013265920, 99]

-- Exactly 399 acceptable words, then only 398. Zero is a valid pad word.
def rejectedSuffix (n : Nat) : PointString :=
  BitVec.ofNat (2688 * 8) (2 ^ (32 * n) - 1)

#guard padTest (rejectedSuffix 273) 0 == 0
#guard padTest (rejectedSuffix 274) 0 == Nat.shiftLeft 1 1024
#guard (pad .committed (rejectedSuffix 273)).isSome
#guard (pad .committed (rejectedSuffix 274)).isNone
#guard (pad .publicResult (rejectedSuffix 428)).isSome
#guard (pad .publicResult (rejectedSuffix 429)).isNone

end

section
open Sharing

-- Length occupies byte zero, in the low byte here. Rows 1 and 2
-- both contain "a". Row 31 contains 63 bytes of ff.
def longest := (~~~0#512) ^^^ 0xc0#512

def outputs : Table 512 := fun i =>
  if i.val = 31 then longest
  else if i.val = 1 ∨ i.val = 2 then 0x6101#512
  else 0#512

def isLongest : Table 1 := fun i => if i.val = 31 then 1#1 else 0#1

#guard select 0 == 1#32
#guard select 31 == 0x80000000#32
#guard replies outputs 1 0x80000002#32 == (longest ^^^ 0x6101#512, longest)
#guard replies outputs 0 6#32 == (0#512, 0#512)
#guard replies isLongest 31 0xffffffff#32 == (1#1, 0#1)

def checkRow (i : Row) (q : Query) : Bool :=
  reconstruct (replies outputs i q) == outputs i &&
  reconstruct (replies isLongest i q) == isLongest i &&
  together .first outputs i q == simulateTogether .first outputs (outputs i) q &&
  together .second outputs i q ==
    simulateTogether .second outputs (outputs i) (select i ^^^ q)

#guard (List.finRange 32).all fun i =>
  [0#32, 0x80000001#32, 0x5533aa77#32, 0xffffffff#32].all (checkRow i)

-- Adaptive mixed-width schedule: 1-bit predicate first, then 512-bit exact result.
def mixedReplies (row2 : Row) : Schedule AnyRequest RecipientView 2 :=
  .ask ⟨1, isLongest, 31⟩ fun _ =>
    .ask ⟨512, outputs, row2⟩ fun _ => .stop

def mixedCoins : Coins 2 := (0xffffffff#32, (0x80000002#32, ()))

#guard (mixedReplies 1).run (fun r q => ⟨r.width, replies r.table r.row q⟩) mixedCoins ==
  ((mixedReplies 1).erase AnyRequest.disclose).run
    (fun d q => ⟨d.1, (simulateTogether .first d.2.1 d.2.2 q).2⟩)
    ((privateAnyReplies (mixedReplies 1)).coins.forward mixedCoins)

-- Rows 1 and 2 have identical outputs, so their erased disclosure schedules agree.
example : (mixedReplies 1).erase AnyRequest.disclose =
    (mixedReplies 2).erase AnyRequest.disclose := rfl

end

end Checks
