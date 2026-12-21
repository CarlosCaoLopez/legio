/-
  Árbol de páginas degenerado (cada nodo: una página y el nodo siguiente).

  Bajar un millón de niveles son un millón de saltos de memoria, uno detrás de otro. Pero cada nodo
  lleva `/Count`. Si una comprobación LOCAL (cada nodo contra su hijo, en paralelo y sin orden) sale
  bien, el nodo del nivel k es el que tiene `/Count = Count(raíz) - k`: se encuentra con una tabla.
  Si la comprobación falla (un `/Count` que miente), se baja nivel a nivel.
  Sin Mathlib. Lean 4.35.0.
-/
namespace Cadena

structure Nodo where
  (pagina : Nat) (sig : Option Nat) (count : Nat)

abbrev Tabla := Nat → Option Nodo

/-- Lo que dice la norma: bajar `k` niveles desde `r`. -/
def baja (T : Tabla) : Nat → Nat → Option Nat
  | 0, r => some r
  | k + 1, r => (T r).bind fun n => n.sig.bind (baja T k)

/-- Comprobación local: se hace nodo a nodo, en cualquier orden y en todos los núcleos. -/
def Local (T : Tabla) : Prop := ∀ i n, T i = some n →
  match n.sig with
  | none => n.count = 1
  | some j => ∃ m, T j = some m ∧ n.count = m.count + 1

/-- No hay dos nodos con el mismo `/Count` (al rellenar la tabla, ninguna casilla se pisa). -/
def Unico (T : Tabla) : Prop := ∀ i j a b, T i = some a → T j = some b → a.count = b.count → i = j

theorem baja_count {T : Tabla} (hl : Local T) (k r : Nat) (nr : Nodo) (hr : T r = some nr)
    (hk : k < nr.count) : ∃ i n, baja T k r = some i ∧ T i = some n ∧ n.count = nr.count - k := by
  induction k generalizing r nr with
  | zero => exact ⟨r, nr, rfl, hr, rfl⟩
  | succ k ih =>
    have h := hl r nr hr
    cases hs : nr.sig with
    | none => rw [hs] at h; simp only at h; omega
    | some j =>
      rw [hs] at h
      obtain ⟨m, hm, hc⟩ := h
      obtain ⟨i, n, h1, h2, h3⟩ := ih j m hm (by omega)
      exact ⟨i, n, by simp [baja, hr, hs, h1], h2, by omega⟩

/-- **TEOREMA.** El nodo cuyo `/Count` es `Count(raíz) - k` es el del nivel `k`. -/
theorem directo {T : Tabla} (hl : Local T) (hu : Unico T) {r k i : Nat} {nr n : Nodo}
    (hr : T r = some nr) (hk : k < nr.count) (hi : T i = some n) (hc : n.count = nr.count - k) :
    baja T k r = some i := by
  obtain ⟨j, m, h1, h2, h3⟩ := baja_count hl k r nr hr hk
  rw [h1, hu j i m n h2 hi (by omega)]

end Cadena
#print axioms Cadena.directo
