/-
  Leer un texto según llega, sin tenerlo entero.

  El lector es un autómata: con cada byte cambia de estado y quizá suelta órdenes. Una orden sale al ver el byte que
  hay detrás de su palabra, así que una palabra pegada al final de lo que ha llegado todavía no ha salido.

  1. `corre_append`   Leer `a` y luego `b` desde donde quedó es leer `a ++ b`.
  2. `corrido_ok`     Si en el corte `k` el lector está como al empezar y desde ahí hasta el final no ha salido nada,
                      se puede tirar lo anterior a `k`, guardar la cola y leer después `cola ++ b`: sale lo mismo.
  3. `partes_ok`      Lo mismo con cualquier número de pedazos, que es el bucle de `recibe_`.

  Lo que hace el C (motor/orden.c, `lee_tramo` con `sigue`): `k` es el final de la última orden completa, donde no hay
  operandos, ni lista, ni cadena, ni comentario abiertos; y no da por leída la palabra que toca el final.
  Coser los segmentos de cada hilo es `Flate.trozos_ok`. Lean 4.35.0, sin Mathlib.
-/
namespace Corrido

/-- Un autómata que suelta cosas: estado final y lo soltado. -/
def corre (d : σ → β → σ × List ω) (s : σ) : List β → σ × List ω
  | [] => (s, [])
  | x :: xs => let r := d s x; let q := corre d r.1 xs; (q.1, r.2 ++ q.2)

theorem corre_append (d : σ → β → σ × List ω) (s : σ) (a b : List β) :
    corre d s (a ++ b) = ((corre d (corre d s a).1 b).1, (corre d s a).2 ++ (corre d (corre d s a).1 b).2) := by
  induction a generalizing s with
  | nil => simp [corre]
  | cons x xs ih => simp [corre, ih, List.append_assoc]

theorem corrido_ok (d : σ → β → σ × List ω) (s : σ) (a b : List β) (k : Nat)
    (hs : (corre d s (a.take k)).1 = s) (hn : (corre d s (a.drop k)).2 = []) :
    corre d s (a ++ b) = ((corre d s (a.drop k ++ b)).1, (corre d s a).2 ++ (corre d s (a.drop k ++ b)).2) := by
  have ha : (corre d s a).2 = (corre d s (a.take k)).2 := by
    have h := corre_append d s (a.take k) (a.drop k)
    rw [List.take_append_drop, hs, hn] at h
    simp [h]
  have h := corre_append d s (a.take k) (a.drop k ++ b)
  rw [← List.append_assoc, List.take_append_drop, hs] at h
  rw [h, ha]

/-- El bucle: `cola` es lo guardado, `corta` elige el corte de lo que hay. Devuelve lo soltado y la cola que queda. -/
def partes (d : σ → β → σ × List ω) (corta : List β → Nat) (s : σ) (cola : List β) : List (List β) → List ω × List β
  | [] => ([], cola)
  | p :: ps =>
    let a := cola ++ p
    let r := partes d corta s (a.drop (corta a)) ps
    ((corre d s a).2 ++ r.1, r.2)

/-- `corta` siempre deja al lector como al empezar y sin nada soltado detrás. -/
def Corta (d : σ → β → σ × List ω) (s : σ) (corta : List β → Nat) : Prop :=
  ∀ a : List β, (corre d s (a.take (corta a))).1 = s ∧ (corre d s (a.drop (corta a))).2 = []

theorem partes_ok (d : σ → β → σ × List ω) (corta : List β → Nat) (s : σ) (hc : Corta d s corta)
    (cola : List β) (ps : List (List β)) (h0 : (corre d s cola).2 = []) :
    (corre d s (cola ++ ps.flatten)).2 = (partes d corta s cola ps).1 := by
  induction ps generalizing cola with
  | nil => simp [partes, h0]
  | cons p ps ih =>
    have ⟨hs, hn⟩ := hc (cola ++ p)
    have h := corrido_ok d s (cola ++ p) ps.flatten (corta (cola ++ p)) hs hn
    rw [List.flatten_cons, ← List.append_assoc, h]
    simp only [partes]
    rw [ih _ hn]

end Corrido

#print axioms Corrido.corrido_ok
#print axioms Corrido.partes_ok
