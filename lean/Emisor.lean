import Cadena
import Flate
import Hojas
import Oclusion
import Rondas
/-
  El emisor: un lenguaje pequeño de condiciones enteras que se demuestran y se imprimen en C.

  Cada condición tiene dos lecturas: `vale`, con enteros de verdad, que es con la que se demuestra lo que significa; y
  `enC`, la de una máquina con `int64_t`, que da `none` si algún paso se desborda (en C, comportamiento indefinido).
  `sana` calcula cotas antes de emitir y `sana_ok` demuestra que entonces las dos coinciden para TODAS las entradas
  dentro de la cota. `funcion` se niega a imprimir lo que no es sano. Lean 4.35.0, sin Mathlib.

  Uso:  lake exe emisor CARPETA     (escribe todos los ficheros de gen/)
-/
namespace Emisor

inductive E where
  | v (i : Nat)
  | k (n : Int)
  | mas (a b : E)
  | menos (a b : E)
  | por (a b : E)

inductive B where
  | igual (a b : E)
  | menor (a b : E)
  | divide (p e : E)          -- p > 0 y e es múltiplo de p
  | y (a b : B)
  | si (c a b : B)

/-! ## Las dos lecturas -/

def E.vale (r : Nat → Int) : E → Int
  | v i => r i
  | k n => n
  | mas a b => a.vale r + b.vale r
  | menos a b => a.vale r - b.vale r
  | por a b => a.vale r * b.vale r

def B.vale (r : Nat → Int) : B → Bool
  | igual a b => decide (a.vale r = b.vale r)
  | menor a b => decide (a.vale r < b.vale r)
  | divide p e => decide (0 < p.vale r) && decide (e.vale r % p.vale r = 0)
  | y a b => a.vale r && b.vale r
  | si c a b => if c.vale r then a.vale r else b.vale r

/-- Un resultado de `int64_t`, o nada si no cabe. -/
def cabe (z : Int) : Option Int := if z.natAbs < 2 ^ 63 then some z else none

def E.enC (r : Nat → Int) : E → Option Int
  | v i => cabe (r i)
  | k n => cabe n
  | mas a b => (a.enC r).bind fun x => (b.enC r).bind fun z => cabe (x + z)
  | menos a b => (a.enC r).bind fun x => (b.enC r).bind fun z => cabe (x - z)
  | por a b => (a.enC r).bind fun x => (b.enC r).bind fun z => cabe (x * z)

/-- `&&` y `?:` no miran la segunda parte si no hace falta. El resto de C es cero justo cuando lo es el de Lean. -/
def B.enC (r : Nat → Int) : B → Option Bool
  | igual a b => (a.enC r).bind fun x => (b.enC r).map fun z => decide (x = z)
  | menor a b => (a.enC r).bind fun x => (b.enC r).map fun z => decide (x < z)
  | divide p e => (p.enC r).bind fun x => if 0 < x then (e.enC r).map fun z => decide (Int.tmod z x = 0) else some false
  | y a b => (a.enC r).bind fun x => if x then b.enC r else some false
  | si c a b => (c.enC r).bind fun x => if x then a.enC r else b.enC r

/-! ## Cotas -/

/-- Lo más que puede valer, en valor absoluto, si cada variable vale como mucho `M`. -/
def E.cota (M : Nat) : E → Nat
  | v _ => M
  | k n => n.natAbs
  | mas a b | menos a b => a.cota M + b.cota M
  | por a b => a.cota M * b.cota M

def E.sana (M : Nat) : E → Bool
  | v i => decide ((v i).cota M < 2 ^ 63)
  | k n => decide ((k n).cota M < 2 ^ 63)
  | mas a b => a.sana M && b.sana M && decide ((mas a b).cota M < 2 ^ 63)
  | menos a b => a.sana M && b.sana M && decide ((menos a b).cota M < 2 ^ 63)
  | por a b => a.sana M && b.sana M && decide ((por a b).cota M < 2 ^ 63)

def B.sana (M : Nat) : B → Bool
  | igual a b | menor a b | divide a b => a.sana M && b.sana M
  | y a b => a.sana M && b.sana M
  | si c a b => c.sana M && a.sana M && b.sana M

theorem cota_ok {r : Nat → Int} {M : Nat} (h : ∀ i, (r i).natAbs ≤ M) (e : E) : (e.vale r).natAbs ≤ e.cota M := by
  induction e with
  | v i => exact h i
  | k n => exact Nat.le_refl _
  | mas a b iha ihb => simp only [E.vale, E.cota]; omega
  | menos a b iha ihb => simp only [E.vale, E.cota]; omega
  | por a b iha ihb => simp only [E.vale, E.cota, Int.natAbs_mul]; exact Nat.mul_le_mul iha ihb

theorem E.sana_ok {r : Nat → Int} {M : Nat} (h : ∀ i, (r i).natAbs ≤ M) (e : E) (hs : e.sana M = true) :
    e.enC r = some (e.vale r) := by
  have hc := cota_ok h e
  induction e with
  | v i => simp only [E.sana, decide_eq_true_eq] at hs; simp only [E.enC, E.vale, cabe] at *; rw [ite_eq_left (by omega)]
  | k n => simp only [E.sana, decide_eq_true_eq] at hs; simp only [E.enC, E.vale, cabe] at *; rw [ite_eq_left (by omega)]
  | mas a b iha ihb | menos a b iha ihb | por a b iha ihb =>
    simp only [E.sana, Bool.and_eq_true, decide_eq_true_eq] at hs
    obtain ⟨⟨ha, hb⟩, hl⟩ := hs
    simp only [E.enC, iha ha (cota_ok h a), ihb hb (cota_ok h b), Option.bind_some, cabe]
    simp only [E.vale] at hc ⊢
    rw [ite_eq_left (by omega)]

/-- **TEOREMA.** Lo que se emite no se desborda nunca y da lo mismo que con enteros de verdad. -/
theorem B.sana_ok {r : Nat → Int} {M : Nat} (h : ∀ i, (r i).natAbs ≤ M) (b : B) (hs : b.sana M = true) :
    b.enC r = some (b.vale r) := by
  induction b with
  | igual a b | menor a b =>
    simp only [B.sana, Bool.and_eq_true] at hs
    simp [B.enC, B.vale, E.sana_ok h a hs.1, E.sana_ok h b hs.2]
  | divide a b =>
    simp only [B.sana, Bool.and_eq_true] at hs
    simp only [B.enC, B.vale, E.sana_ok h a hs.1, E.sana_ok h b hs.2, Option.bind_some, Option.map_some]
    split
    · rename_i hp
      have : (Int.tmod (b.vale r) (a.vale r) = 0) ↔ (b.vale r % a.vale r = 0) := by
        rw [← Int.dvd_iff_tmod_eq_zero, ← Int.dvd_iff_emod_eq_zero]
      simp [hp, this]
    · rename_i hp; simp [hp]
  | y a b iha ihb =>
    simp only [B.sana, Bool.and_eq_true] at hs
    simp only [B.enC, B.vale, iha hs.1, ihb hs.2, Option.bind_some]
    cases a.vale r <;> simp
  | si c a b ihc iha ihb =>
    simp only [B.sana, Bool.and_eq_true] at hs
    simp only [B.enC, B.vale, ihc hs.1.1, iha hs.1.2, ihb hs.2, Option.bind_some]
    cases c.vale r <;> simp

/-! ## Impresión -/

def E.c (n : Nat → String) : E → String
  | v i => n i
  | k z => if z < 0 then s!"(-INT64_C({z.natAbs}))" else s!"INT64_C({z})"
  | mas a b => s!"({a.c n} + {b.c n})"
  | menos a b => s!"({a.c n} - {b.c n})"
  | por a b => s!"({a.c n} * {b.c n})"

def B.c (n : Nat → String) : B → String
  | igual a b => s!"({a.c n} == {b.c n})"
  | menor a b => s!"({a.c n} < {b.c n})"
  | divide p e => s!"({p.c n} > 0 && {e.c n} % {p.c n} == 0)"
  | y a b => s!"({a.c n}\n        && {b.c n})"
  | si c a b => s!"({c.c n} ? {a.c n} : {b.c n})"

/-- Con una prueba de que es sana para la cota; sin ella no hay función que imprimir. -/
def funcion (nombre args doc : String) (n : Nat → String) (M : Nat) (b : B) (_ : b.sana M = true) : String :=
  s!"// {doc}\n// No se desborda si cada argumento vale como mucho {M} en valor absoluto (Emisor.B.sana_ok).\n" ++
  s!"static inline int {nombre}({args}) \{\n    return {b.c n};\n}\n"

/-! ## `Flate.cose`: un trozo empieza justo donde acabó el anterior -/

def coseB : B := .igual (.v 0) (.v 1)

theorem cose_ok (a b : Nat) : coseB.vale (fun i => if i = 0 then (a : Int) else b) = true ↔ b = a := by
  simp only [coseB, B.vale, E.vale, decide_eq_true_eq]; simp; omega

/-! ## `Cadena.Local`: el /Count de cada nodo contra el de su hijo. v0: ¿tiene hijo?, v1: count, v2: el del hijo -/

def localB : B := .si (.igual (.v 0) (.k 0)) (.igual (.v 1) (.k 1)) (.igual (.v 1) (.mas (.v 2) (.k 1)))

def rLocal (tiene : Bool) (c h : Nat) : Nat → Int
  | 0 => if tiene then 1 else 0
  | 1 => c
  | _ => h

theorem local_ok (T : Cadena.Tabla)
    (h : ∀ i n, T i = some n → (∀ j, n.sig = some j → ∃ m, T j = some m) ∧
      ∀ hc, (∀ j m, n.sig = some j → T j = some m → hc = m.count) → localB.vale (rLocal n.sig.isSome n.count hc) = true) :
    Cadena.Local T := by
  intro i n hn
  obtain ⟨h1, h2⟩ := h i n hn
  cases hs : n.sig with
  | none =>
    have := h2 0 (by simp [hs])
    simp only [hs, localB, rLocal, B.vale, E.vale, Option.isSome] at this
    simp at this; simp only; omega
  | some j =>
    obtain ⟨m, hm⟩ := h1 j hs
    have := h2 m.count (by intro j' m' h3 h4; rw [hs] at h3; cases h3; rw [hm] at h4; cases h4; rfl)
    simp only [hs, localB, rLocal, B.vale, E.vale, Option.isSome] at this
    simp at this
    exact ⟨m, hm, by omega⟩

/-! ## `Rondas.Enlace`: las nueve igualdades, módulo p -/

/-- Las variables de un paso, en el orden en que las recibe el C. -/
structure Pas where
  (p b d : Int) (c : Rondas.Coord Int) (bl : Rondas.Bloque Int) (c2 : Rondas.Coord Int)

def Pas.r (q : Pas) : Nat → Int
  | 0 => q.p | 1 => q.b | 2 => q.d
  | 3 => q.c.lam | 4 => q.c.mu | 5 => q.c.lamP | 6 => q.c.muP | 7 => q.c.al | 8 => q.c.be | 9 => q.c.ga
  | 10 => q.bl.k | 11 => q.bl.n11 | 12 => q.bl.n12 | 13 => q.bl.n21 | 14 => q.bl.n22 | 15 => q.bl.w1 | 16 => q.bl.w2
  | 17 => q.c2.lam | 18 => q.c2.mu | 19 => q.c2.lamP | 20 => q.c2.muP | 21 => q.c2.al | 22 => q.c2.be | 23 => q.c2.ga
  | _ => 0

def nombres : Nat → String
  | 0 => "p" | 1 => "b" | 2 => "d"
  | 3 => "c.lam" | 4 => "c.mu" | 5 => "c.lamP" | 6 => "c.muP" | 7 => "c.al" | 8 => "c.be" | 9 => "c.ga"
  | 10 => "bl.k" | 11 => "bl.n11" | 12 => "bl.n12" | 13 => "bl.n21" | 14 => "bl.n22" | 15 => "bl.w1" | 16 => "bl.w2"
  | 17 => "c2.lam" | 18 => "c2.mu" | 19 => "c2.lamP" | 20 => "c2.muP" | 21 => "c2.al" | 22 => "c2.be" | 23 => "c2.ga"
  | _ => "0"

local infixl:65 " +' " => E.mas
local infixl:65 " -' " => E.menos
local infixl:70 " *' " => E.por

/-- `a = b` módulo p. -/
def mod (a b : E) : B := .divide (.v 0) (a -' b)

def enlaceB : B :=
  .y (mod (.v 17 *' .v 14) (.v 3 *' .v 3)) <|
  .y (mod (.v 17 *' (.v 13 +' .v 14 *' .v 7)) (.k 2 *' (.v 3 *' .v 4))) <|
  .y (mod (.v 17 *' (.v 14 *' .v 8)) (.v 1 *' .v 5)) <|
  .y (mod (.v 17 *' (.v 14 *' (.v 9 +' .v 10) +' .v 16) +' .v 18) (.v 4 *' .v 4 +' .v 1 *' .v 6 +' .v 2)) <|
  .y (mod (.v 19) (.v 3)) <|
  .y (mod (.v 20) (.v 4)) <|
  .y (mod (.v 21 *' .v 14) (.v 12)) <|
  .y (mod (.v 22) (.v 11 -' .v 21 *' .v 13)) <|
  mod (.v 23) (.v 15 -' .v 21 *' .v 16)

/-- Un entero, leído módulo `n`. -/
def en (n : Nat) [NeZero n] (z : Int) : Fin n := Fin.ofNat n (z % n).toNat

section
variable {n : Nat} [NeZero n]

theorem en_val (z : Int) : ((en n z).val : Int) = z % n := by
  have hn : (0 : Int) < n := by have := NeZero.ne n; omega
  have h1 := Int.emod_nonneg z (by omega : (n : Int) ≠ 0)
  have h2 := Int.emod_lt_of_pos z hn
  simp only [en, Fin.ofNat]
  rw [Nat.mod_eq_of_lt (by omega)]; omega

theorem en_eq {a b : Int} : en n a = en n b ↔ (a - b) % n = 0 := by
  rw [Fin.ext_iff, ← Int.natCast_inj, en_val, en_val, Int.emod_eq_emod_iff_emod_sub_eq_zero]

theorem en_mas (a b : Int) : en n (a + b) = en n a + en n b := by
  rw [Fin.ext_iff, ← Int.natCast_inj, Fin.val_add, Int.natCast_emod, Int.natCast_add, en_val, en_val, en_val]
  exact Int.add_emod a b n

theorem en_por (a b : Int) : en n (a * b) = en n a * en n b := by
  rw [Fin.ext_iff, ← Int.natCast_inj, Fin.val_mul, Int.natCast_emod, Int.natCast_mul, en_val, en_val, en_val]
  exact Int.mul_emod a b n

theorem en_menos (a b : Int) : en n (a - b) = en n a - en n b := by
  have h : en n (a - b) + en n b = en n a := by rw [← en_mas]; congr 1; omega
  rw [← h]; open Lean.Grind in grind

theorem en_dos (a : Int) : en n (2 * a) = 2 * en n a := by
  have : (2 : Int) * a = a + a := by omega
  rw [this, en_mas]; open Lean.Grind in grind

theorem dos_por (a : Int) : en n 2 * en n a = 2 * en n a := by rw [← en_por, en_dos]

end

def coord (n : Nat) [NeZero n] (c : Rondas.Coord Int) : Rondas.Coord (Fin n) :=
  ⟨en n c.lam, en n c.mu, en n c.lamP, en n c.muP, en n c.al, en n c.be, en n c.ga⟩
def bloque (n : Nat) [NeZero n] (b : Rondas.Bloque Int) : Rondas.Bloque (Fin n) :=
  ⟨en n b.k, en n b.n11, en n b.n12, en n b.n21, en n b.n22, en n b.w1, en n b.w2⟩

/-- **TEOREMA.** Si el C dice que sí, las nueve igualdades valen en los enteros módulo p, y con ellas `Rondas.normal_ok`. -/
theorem enlace_ok (n : Nat) [NeZero n] (q : Pas) (hp : q.p = n) (h : enlaceB.vale q.r = true) :
    Rondas.Enlace (coord n q.c) (bloque n q.bl) (coord n q.c2) (en n q.b) (en n q.d) := by
  simp only [enlaceB, mod, B.vale, E.vale, Pas.r, Bool.and_eq_true, decide_eq_true_eq, hp] at h
  obtain ⟨⟨_, h1⟩, ⟨_, h2⟩, ⟨_, h3⟩, ⟨_, h4⟩, ⟨_, h5⟩, ⟨_, h6⟩, ⟨_, h7⟩, ⟨_, h8⟩, ⟨_, h9⟩⟩ := h
  rw [← en_eq] at h1 h2 h3 h4 h5 h6 h7 h8 h9
  simp only [en_mas, en_por, en_menos] at h1 h2 h3 h4 h5 h6 h7 h8 h9
  rw [← en_por q.c.lam q.c.mu, dos_por, en_por] at h2
  constructor <;> simp only [coord, bloque] <;> assumption

/-! ## Los ficheros -/

def cabecera (de : String) (incluye : String := "#include <stdint.h>\n") : String :=
  s!"// GENERADO por lean/Emisor.lean a partir de {de}. No se edita a mano: ./genera.sh lo vuelve a escribir.\n#pragma once\n{incluye}"

def fCose : String := cabecera "Flate.cose" ++
  funcion "cose_" "int64_t a, int64_t b" "¿Empieza un trozo justo donde acabó el anterior? (Emisor.cose_ok, Flate.trozos_ok)"
    (fun i => if i = 0 then "a" else "b") (2 ^ 62) coseB (by decide) ++
  "static inline int cose(uint64_t a, uint64_t b) { return a < (UINT64_C(1) << 62) && b < (UINT64_C(1) << 62) && cose_((int64_t)a, (int64_t)b); }\n"

def fCadena : String := cabecera "Cadena.Local" ++
  funcion "cadena_local" "int64_t tiene, int64_t count, int64_t hijo" "El /Count de un nodo contra el de su hijo (Emisor.local_ok, Cadena.directo)."
    (fun | 0 => "tiene" | 1 => "count" | _ => "hijo") (2 ^ 40) localB (by decide)

def fEnlace : String := cabecera "Rondas.Enlace" ++
  "typedef struct { int64_t k, n11, n12, n21, n22, w1, w2; } BloqueR;\ntypedef struct { int64_t lam, mu, lamP, muP, al, be, ga; } Coord;\n" ++
  funcion "enlace" "int64_t p, Coord c, BloqueR bl, Coord c2, int64_t b, int64_t d" "Las nueve igualdades de un paso, módulo p (Emisor.enlace_ok, Rondas.normal_ok)."
    nombres 10000 enlaceB (by decide)

end Emisor

def main (a : List String) : IO UInt32 := do
  let [dir] := a | do IO.eprintln "uso: lake exe emisor CARPETA"; return 2
  IO.FS.createDirAll dir
  for (n, t) in [("cose.h", Emisor.fCose), ("cadena.h", Emisor.fCadena), ("enlace.h", Emisor.fEnlace), ("hojas.h", Hojas.texto), ("nucleo.h", Oclusion.texto)] do
    IO.FS.writeFile (System.FilePath.mk dir / n) t
    IO.println s!"{n} escrito"
  return 0

#print axioms Emisor.B.sana_ok
#print axioms Emisor.cose_ok
#print axioms Emisor.local_ok
#print axioms Emisor.enlace_ok
