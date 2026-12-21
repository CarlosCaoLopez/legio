/-
  Inflar (o leer texto) por trozos, en paralelo, sin saber qué hay antes de cada trozo.

  1. `trozos_ok`      Vale para cualquier lector determinista que avance por estados: los bits de Deflate, los
                      operadores de un contenido. Cada hilo adivina dónde empieza el suyo; si al acabar cada trozo
                      el estado es justo el que supuso el siguiente, pegarlos es la lectura en serie.
  2. `marcadores_ok`  Un trozo se puede descomprimir sin conocer los 32 KB de antes: donde haría falta un byte de
                      esa ventana se deja una marca, y al final se sustituye. Da lo mismo que en serie.
  3. `ventana_ok`     La ventana del trozo siguiente sale solo del final de este: es la única cadena en serie.

  Lo que comprueba el C en cada fichero: `cose` (una comparación por trozo) y que la distancia no pase de la
  ventana (`infla` da `none`). Si algo falla, ese trozo se repite en serie. Lean 4.35.0, sin Mathlib.
-/
namespace Flate

/-! ## 1. Leer por trozos -/

/-- `n` pasos de un lector determinista: lo leído y el estado en que queda. -/
def corre (lee : σ → Option (ω × σ)) : Nat → σ → Option (List ω × σ)
  | 0, s => some ([], s)
  | n + 1, s => match lee s with
    | none => none
    | some (o, s') => (corre lee n s').map fun (os, t) => (o :: os, t)

theorem corre_suma {lee : σ → Option (ω × σ)} {n m : Nat} {s t u : σ} {os qs : List ω}
    (h1 : corre lee n s = some (os, t)) (h2 : corre lee m t = some (qs, u)) :
    corre lee (n + m) s = some (os ++ qs, u) := by
  induction n generalizing s os with
  | zero => simp only [corre, Option.some.injEq, Prod.mk.injEq] at h1; simp [← h1.1, h1.2, h2]
  | succ n ih =>
    rw [Nat.succ_add]
    simp only [corre] at h1 ⊢
    cases hl : lee s with
    | none => simp [hl] at h1
    | some r =>
      obtain ⟨o, s'⟩ := r
      simp only [hl, Option.map_eq_some_iff] at h1 ⊢
      obtain ⟨⟨os', t'⟩, hc, he⟩ := h1
      simp only [Prod.mk.injEq] at he
      obtain ⟨rfl, rfl⟩ := he
      exact ⟨(os' ++ qs, u), ih hc, rfl⟩

/-- Lo que entrega un hilo: dónde supuso que empezaba, cuánto leyó, qué salió y dónde acabó. -/
structure Trozo (σ ω : Type) where
  ini : σ
  n : Nat
  ops : List ω
  fin : σ

/-- Cada trozo empieza justo donde acabó el anterior (el primero, en `s`): lo que comprueba el C. -/
def cose (s : σ) : List (Trozo σ ω) → Prop
  | [] => True
  | t :: ts => t.ini = s ∧ cose t.fin ts

def ultimo (s : σ) : List (Trozo σ ω) → σ
  | [] => s
  | t :: ts => ultimo t.fin ts

theorem trozos_ok {lee : σ → Option (ω × σ)} (ts : List (Trozo σ ω)) (s : σ)
    (hbien : ∀ t ∈ ts, corre lee t.n t.ini = some (t.ops, t.fin)) (hc : cose s ts) :
    corre lee (ts.map (·.n)).sum s = some (ts.flatMap (·.ops), ultimo s ts) := by
  induction ts generalizing s with
  | nil => simp [corre, ultimo]
  | cons t ts ih =>
    obtain ⟨hi, hr⟩ := hc
    have h1 := hbien t (by simp)
    rw [hi] at h1
    have h2 := ih t.fin (fun q hq => hbien q (by simp [hq])) hr
    simpa [ultimo] using corre_suma h1 h2

/-! ## 2. Descomprimir sin la ventana. La historia va al revés: lo último escrito, primero. -/

inductive Op (α : Type) where
  | lit (a : α)
  | copia (d n : Nat)        -- `n` elementos desde `d + 1` puestos atrás

def Op.map (f : α → β) : Op α → Op β
  | lit a => lit (f a)
  | copia d n => copia d n

def copia (h : List α) (d : Nat) : Nat → Option (List α)
  | 0 => some h
  | n + 1 => match h[d]? with
    | none => none
    | some a => copia (a :: h) d n

def infla (h : List α) : List (Op α) → Option (List α)
  | [] => some h
  | .lit a :: os => infla (a :: h) os
  | .copia d n :: os => match copia h d n with
    | none => none
    | some h' => infla h' os

/-- Descomprimir seguido es descomprimir una parte y luego la otra. -/
theorem infla_append (h : List α) (p q : List (Op α)) :
    infla h (p ++ q) = (infla h p).bind (infla · q) := by
  induction p generalizing h with
  | nil => rfl
  | cons o os ih =>
    cases o with
    | lit a => simp [infla, ih]
    | copia d n => cases hc : copia h d n <;> simp [infla, hc, ih]

theorem copia_map (f : α → β) (h : List α) (d n : Nat) :
    copia (h.map f) d n = (copia h d n).map (List.map f) := by
  induction n generalizing h with
  | zero => rfl
  | succ n ih =>
    simp only [copia, List.getElem?_map]
    cases h[d]? with
    | none => rfl
    | some a => simpa using ih (a :: h)

/-- Descomprimir no mira qué valen los elementos: sustituir antes o después da igual. -/
theorem infla_map (f : α → β) (h : List α) (ops : List (Op α)) :
    infla (h.map f) (ops.map (Op.map f)) = (infla h ops).map (List.map f) := by
  induction ops generalizing h with
  | nil => rfl
  | cons o os ih =>
    cases o with
    | lit a => simpa [infla, Op.map] using ih (a :: h)
    | copia d n =>
      simp only [List.map_cons, Op.map, infla, copia_map]
      cases copia h d n with
      | none => rfl
      | some h' => simpa using ih h'

theorem copia_mas {h s : List α} {d n : Nat} (r : List α) (hs : copia h d n = some s) :
    copia (h ++ r) d n = some (s ++ r) := by
  induction n generalizing h with
  | zero => simp only [copia, Option.some.injEq] at hs ⊢; rw [hs]
  | succ n ih =>
    simp only [copia] at hs ⊢
    cases hd : h[d]? with
    | none => simp [hd] at hs
    | some a =>
      have hlt : d < h.length := (List.getElem?_eq_some_iff.mp hd).1
      rw [List.getElem?_append_left hlt, hd]
      simp only [hd] at hs
      exact ih hs

/-- Si basta con la ventana, lo que haya antes de ella no cambia nada. -/
theorem infla_mas {h s : List α} (r : List α) (ops : List (Op α)) (hs : infla h ops = some s) :
    infla (h ++ r) ops = some (s ++ r) := by
  induction ops generalizing h with
  | nil => simp only [infla, Option.some.injEq] at hs ⊢; rw [hs]
  | cons o os ih =>
    cases o with
    | lit a => exact ih (h := a :: h) hs
    | copia d n =>
      simp only [infla] at hs ⊢
      cases hc : copia h d n with
      | none => simp [hc] at hs
      | some h' => simp only [hc] at hs; rw [copia_mas r hc]; exact ih hs

/-- Un byte conocido o «el que esté en el puesto `i` de la ventana» (16 bits en C). -/
inductive Marca where
  | byte (b : UInt8)
  | ventana (i : Nat)

def sustituye (w : List UInt8) : Marca → UInt8
  | .byte b => b
  | .ventana i => w.getD i 0

def marcas (n : Nat) : List Marca := (List.range n).map .ventana

theorem marcas_map (w : List UInt8) : (marcas w.length).map (sustituye w) = w := by
  apply List.ext_getElem?
  intro i
  by_cases h : i < w.length <;> simp [marcas, sustituye, h] <;> omega

theorem marcadores_ok (w r : List UInt8) (ops : List (Op UInt8)) {s : List Marca}
    (hs : infla (marcas w.length) (ops.map (Op.map .byte)) = some s) :
    infla (w ++ r) ops = some (s.map (sustituye w) ++ r) := by
  have h := infla_map (sustituye w) (marcas w.length) (ops.map (Op.map .byte))
  have hops : (ops.map (Op.map Marca.byte)).map (Op.map (sustituye w)) = ops := by
    rw [List.map_map]
    conv => rhs; rw [← List.map_id ops]
    apply List.map_congr_left
    intro o _
    cases o <;> rfl
  rw [marcas_map, hops, hs] at h
  exact infla_mas r ops h

/-! ## 3. La ventana del siguiente -/

theorem ventana_ok (w r : List UInt8) (s : List Marca) (k : Nat) (hk : k ≤ s.length) :
    (s.map (sustituye w) ++ r).take k = (s.take k).map (sustituye w) := by
  rw [List.take_append_of_le_length (by simpa using hk), List.map_take]

end Flate

#print axioms Flate.trozos_ok
#print axioms Flate.marcadores_ok
#print axioms Flate.ventana_ok
