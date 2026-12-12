/* Lógica reutilizable para cuestionarios de autoevaluación y diagramas paso a paso */
document.addEventListener("DOMContentLoaded", () => {
  // 1. Inicializar cuestionarios interactivos (.quiz-container)
  const quizzes = document.querySelectorAll(".quiz-container");
  quizzes.forEach((quiz) => {
    const checkBtn = quiz.querySelector('[data-quiz-action="check"]');
    const resetBtn = quiz.querySelector('[data-quiz-action="reset"]');
    const scoreBox = quiz.querySelector(".quiz-score");
    const questions = quiz.querySelectorAll(".quiz-question");

    if (checkBtn) {
      checkBtn.addEventListener("click", () => {
        let aciertos = 0;
        let respondidas = 0;

        questions.forEach((q) => {
          const selected = q.querySelector('input[type="radio"]:checked');
          const feedback = q.querySelector(".quiz-feedback");
          if (selected) {
            respondidas++;
            const esCorrecta = selected.getAttribute("data-correct") === "true";
            const explicacion = selected.getAttribute("data-explain") || "";
            if (esCorrecta) {
              aciertos++;
              if (feedback) {
                feedback.style.display = "block";
                feedback.innerHTML = `<strong>[CORRECTO]</strong> ${explicacion}`;
              }
            } else {
              if (feedback) {
                feedback.style.display = "block";
                feedback.innerHTML = `<strong>[INCORRECTO]</strong> ${explicacion}`;
              }
            }
          } else if (feedback) {
            feedback.style.display = "block";
            feedback.innerHTML = "<strong>[SIN RESPONDER]</strong> Selecciona una opción antes de corregir.";
          }
        });

        if (scoreBox) {
          scoreBox.style.display = "block";
          const total = questions.length;
          let comentario = "";
          if (aciertos === total) {
            comentario = "¡Excelente trabajo! Dominas todos los conceptos de esta sección.";
          } else if (aciertos >= Math.ceil(total * 0.6)) {
            comentario = "Buen resultado. Repasa las explicaciones de las preguntas falladas antes de pasar al siguiente tema.";
          } else {
            comentario = "Conviene releer la teoría con calma y ejecutar los ejemplos en tu terminal antes de avanzar.";
          }
          scoreBox.textContent = `Resultado: ${aciertos} / ${total} aciertos (${respondidas} respondidas). ${comentario}`;
        }
      });
    }

    if (resetBtn) {
      resetBtn.addEventListener("click", () => {
        questions.forEach((q) => {
          const radios = q.querySelectorAll('input[type="radio"]');
          radios.forEach((r) => (r.checked = false));
          const feedback = q.querySelector(".quiz-feedback");
          if (feedback) {
            feedback.style.display = "none";
            feedback.innerHTML = "";
          }
        });
        if (scoreBox) {
          scoreBox.style.display = "none";
          scoreBox.textContent = "";
        }
      });
    }
  });

  // 2. Inicializar simuladores de diagramas paso a paso (.sim-widget)
  const simulators = document.querySelectorAll(".sim-widget");
  simulators.forEach((sim) => {
    const steps = sim.querySelectorAll(".sim-step");
    const prevBtn = sim.querySelector('[data-sim-action="prev"]');
    const nextBtn = sim.querySelector('[data-sim-action="next"]');
    const indicator = sim.querySelector(".sim-indicator");
    let current = 0;

    const renderStep = () => {
      steps.forEach((step, idx) => {
        step.style.display = idx === current ? "block" : "none";
      });
      if (indicator) {
        indicator.textContent = `Paso ${current + 1} de ${steps.length}`;
      }
      if (prevBtn) prevBtn.disabled = current === 0;
      if (nextBtn) nextBtn.disabled = current === steps.length - 1;
    };

    if (steps.length > 0) {
      renderStep();
      if (prevBtn) {
        prevBtn.addEventListener("click", () => {
          if (current > 0) {
            current--;
            renderStep();
          }
        });
      }
      if (nextBtn) {
        nextBtn.addEventListener("click", () => {
          if (current < steps.length - 1) {
            current++;
            renderStep();
          }
        });
      }
    }
  });
});
