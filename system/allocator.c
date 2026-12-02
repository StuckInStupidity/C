#include <stdlib.h>

struct list_node {
    struct list_node *next;
    void *data;
};

struct bin {
    int available;
    size_t size;
    char *start_pos;
};

char *first_fit(size_t size, struct list_node *bin_list){
	if(!bin_list) return NULL;
	struct list_node *tmp = bin_list;
	struct bin *t = NULL;
	while(tmp){
		t = tmp->data;
		if(t->available && t->size >= size) break;
		tmp=tmp->next;
	}
	if(!tmp) return NULL;
	struct list_node *a = malloc(sizeof(struct list_node));
	a->next = tmp->next;
	struct bin *r = malloc(sizeof(struct bin));
	r->available = 1;
	r->size = ((t->size) - size);
	r->start_pos = ((t->start_pos) + size);
	t->size = size;
	t->available = 0;
	a->data = r;
	tmp->next = a;
	return t->start_pos;
}


void free_bin(char *start_pos, struct list_node *bin_list){
	if(!bin_list || !start_pos) return;
	struct list_node *tmp = bin_list;
	while(tmp){
		struct bin *t = tmp->data;
		if(t->start_pos==start_pos){
			t->available = 1;
			break;
		}
		tmp = tmp->next;
	}
}

void defragment(struct list_node *bin_list){
	if(!bin_list) return;
	struct list_node *tmp = bin_list;
	while(tmp){
		struct bin *t = tmp->data;
		if(t->available){
			struct list_node *tt = tmp->next;
			struct bin *r = tt->data;
			while(tt && r->available){
				struct list_node *b = tt;
				struct bin *bb = tt->data;
				t->size += r->size;
				tt=tt->next;
				if(tt) r = tt->data;
				free(bb);free(b);
			}
			tmp->next = tt;
		}
		tmp=tmp->next;
	}
}


