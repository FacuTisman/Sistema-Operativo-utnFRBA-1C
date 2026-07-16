#ifndef SCHEDULER_CPU_
#define SCHEDULER_CPU_

#include "planificador.h"

void* atender_cpu(void*);
void desalojar_cpu(t_cpu*);
void suspender_todos_los_procesos(t_cpu*);
void mandar_info_segmento_memory(int tamanio, int id, int pid);
void manejar_compactacion(t_cpu*);
void mandar_confirmacion_a_cpu(t_cpu*, int ok);
void finalizar_proceso_por_oom(t_cpu* cpu, t_pcb* proceso);
void mandar_id_segmento_memory(int id, int pid);
#endif