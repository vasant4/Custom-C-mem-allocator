#include "../src/myalloc.h"
#include <unistd.h>
#include <string.h>
#include <stdint.h> // for uintptr_t
typedef struct block_header{
	size_t size;
	int is_free;
	struct block_header *next;
	struct block_header *prev;
}block_header_t;

static block_header_t *g_head = NULL;
static block_header_t *g_tail = NULL;
/*
Helper's for dump_block
*/
static void write_str(const char * s){
    size_t len = 0;
    // Count characters until we hit the null-terminator
    while (s[len] != '\0') {
        len++;
    }
    // Write exactly 'len' bytes to file descriptor 1 (stdout)
    write(1, s, len);
}

static void write_hex(void * ptr){
	write_str("0x");
	if(ptr==NULL){
		write_str("0");
		return;
	}
	uintptr_t n = (uintptr_t)ptr;
	char buffer[20];
	int pos = 19;
	const char *hex_chars = "0123456789abcdef";
	while (n>0){
		buffer[pos]= hex_chars[n%16]; /*divide it by 16 instead of 10. Because n % 16 gives us the last digit (a remainder between 0 and 15) */
        pos--;
        n = n / 16; /* divide by 16 to chop of the last digit*/
	}
	write(1, &buffer[pos + 1], 19 - pos);
}

static void write_dec(size_t n){
	if (n == 0) {
	write(1, "0", 1);
	return;
	}

    char buf[24]; 
    
    int pos = 23; 
    while (n > 0) {

        buf[pos] = '0' + (n % 10);
        pos--;       // Move backwards in our buffer
        n = n / 10;  // Chop off the last digit
    }

	write(1, &buf[pos + 1], 23 - pos);
}

void dump_blocks(void){
	block_header_t *current = g_head;
	int i = 0;
	while(current != NULL){
		// printf("block %d: addr=%p size=%zu free=%d\n", i, (void *)current, current->size, current->is_free);
		write_str("block:");
		write_dec(i);
		// write_str("\n");

		write_str(" address: ");
		write_hex((void *) current);
		// write_str("\n");

		write_str(" size: ");
		write_dec(current->size);
		// write_str("\n");

		write_str("free: ");
		write_dec(current->is_free);
		write_str("\n");
		current=current->next;
		i++;
	}
}

int check_invariants(void){
	if(g_head==NULL){
		return 0; // Empty List.
	}
	block_header_t *current = g_head;
	void *program_break = sbrk(0);
	while(current != NULL){
		//Rule 3 - check if the size is > 0 and size is divisible by 16
		if(current->size == 0 || (current->size%16)!=0){
			return 3;
		}
		//rule 4  payload <= brk, and size <= (brk - payload)
		char * current_end_block = (char *)current + sizeof(block_header_t) + current->size;
		if(((char*)current_end_block) > ((char *)program_break)){
			return 4;
		}
		//rule 1  if next exists: end of this block <= next
		if(current->next != NULL){
			if (((char *)current_end_block) > ((char *)current->next)){
				return 1;
			}
		}else{
		/*last = current
		rule 2  last == g_tail  */
			if(current != g_tail){
				return 2;
			}
		}
		// Rule 5: g_head->prev must be NULL
		if (g_head != NULL && g_head->prev != NULL) {
			return 5;
		}
		// Rule 6: Broken doubly-linked list backlink!
		if (current->next != NULL) {
    		if (current->next->prev != current) {
        		return 6;
    		}
		}
		current = current->next;
	}
	return 0; //If everything passed
}

static block_header_t * split_blocks(size_t size,block_header_t *current){
	
	/*Creation of new block and updating it's contents*/
	block_header_t * new_block = (block_header_t *)((char *)current + sizeof(block_header_t)+ size);
	new_block->size = current->size - size - sizeof(block_header_t);		/*Update new block's size*/
	new_block->is_free = 1; 	/*Update is_free to 1 - means free*/
	new_block->next = current->next;
	new_block->prev = current;
	if (new_block->next != NULL) {
    	new_block->next->prev = new_block;
	}
	if(g_tail == current){
		g_tail = new_block; /* Update the tail/last block details in g_tail*/
	}
	/*Updting the new block size and poitner information of exsiting*/
	current->size = size;
	current->next = new_block;
	return current;
}

static block_header_t * get_free_blocks(size_t size){ 
	block_header_t* current = g_head;
	block_header_t* new_split_block;
	while(current != NULL){
		size_t remaining_space = current->size - size;
		if(current->is_free == 1 && current->size >= size){ 
			if(remaining_space >= (sizeof(block_header_t) + 16)){
				new_split_block = split_blocks(size,current);/* Function to split the blocks if the condition matches*/
				new_split_block->is_free=0;
				return new_split_block;
			}
			current->is_free = 0;
			return current;
		}
		current = current-> next;
	}
	return NULL;
}

void *my_calloc(size_t num, size_t size){
	/* Pre-Alignment check*/
	if(num == 0 || size == 0){
		return NULL;
	}
	/*Over flow gaurd*/
	if(num > SIZE_MAX/size){
		return NULL;
	}
	size_t total = num * size;
	void *ptr = my_malloc(total);
	if(ptr !=  NULL){
		memset(ptr, 0, total);
	}
	return ptr;

}

// Need to do Code Clean UP for my_realloc - It Is Too Messy

void *my_realloc(void * ptr, size_t size){
	/* Pre-Alignment check*/
	if(size > SIZE_MAX - 15 || size > PTRDIFF_MAX - sizeof(block_header_t)) { return NULL; }
	if(ptr == NULL){block_header_t *new_block = my_malloc(size);return new_block;}
	if(size == 0){my_free(ptr);return NULL;}
	if(ptr != NULL && size == 0){my_free(ptr); return NULL;}
	if (size > PTRDIFF_MAX - sizeof(block_header_t)) {
		return NULL;
	}

	/* Condition 1:- if the realloc size is less than the current ptr size. */
	size_t aligned_size = (size + 15) & ~((size_t)15);
	block_header_t *header = (block_header_t*)ptr-1;
	if(header->size >= size){
		if((header->size - size) >= (sizeof(block_header_t)+16)){
			block_header_t *new_block = split_blocks(aligned_size, header);
			if(new_block->next->is_free == 1){							/* Merging the blocks if there are two consective blocks*/
				block_header_t *next_block = new_block->next;
				next_block->size = next_block->next->size + sizeof(block_header_t)+next_block->next->size;
				if(next_block->next->next != NULL && (char *)next_block + sizeof(block_header_t)+ next_block->size == (char *)next_block->next){
					next_block->next = next_block->next->next;
				}
				if(next_block->next == g_tail){
					g_tail = next_block;
				}
			}
			return new_block;
		}
	}
	
	/* Condition 2:- If the realloc size is greater than the current ptr size and the next block is free*/
	if(header->size < aligned_size && header->next != NULL && header->next->is_free == 1){
		if(header->next != NULL && header->next->is_free == 1 && (char *)header + sizeof(block_header_t)+ header->size == (char *)header->next && header->size+sizeof(block_header_t)+ header->next->size >= aligned_size){
			header->size = sizeof(block_header_t) + header->next->size;
		}
		if(header->size - aligned_size >= sizeof(block_header_t) + 16){
			void *new_block = split_blocks(aligned_size,header);
			return new_block;
		}
	}
	/* Condition 3:- if it doesn't fit and next is not free then a new block*/
	void *new_ptr = my_malloc(aligned_size);
	if (new_ptr == NULL){
		return NULL;
	}
	memcpy(new_ptr,ptr,header->size);
	my_free(ptr);
	return new_ptr;
}

void *my_malloc(size_t size)
{	
	/* Pre-Alignment check*/
	if (size == 0 || size > SIZE_MAX - 15) {
		return NULL;
	}
	
	size = (size + 15) & ~((size_t)15);

	/* Post-Alignment Check */
	if (size > PTRDIFF_MAX - sizeof(block_header_t)) {
		return NULL;
	}
	block_header_t * free_blocks;
	free_blocks = get_free_blocks(size);

	if(free_blocks){
		return (free_blocks+1);
	}
	void *brkop = sbrk((sizeof(block_header_t) + size));
	
	if (brkop == (void *) -1){
		return NULL;
	}
	//the blueprint on the raw memory!
	block_header_t *header = (block_header_t *)brkop;
	header->size = size;
    header->is_free = 0; // 0 means "in use"
	header->next = NULL;
	header->prev = NULL;

	if (g_head == NULL) {
		g_head = g_tail = header;
	} else {
		header->prev = g_tail;
		g_tail->next = header;
		g_tail = header;
	}
	return (header + 1);
}

void my_free(void *ptr)
{
	if (ptr == NULL) return; //check for NULL pointers
	block_header_t *header = (block_header_t*)ptr-1;
	header->is_free=1;
	/* merge with next block */
	if( (header->next) != NULL && (header->next->is_free) == 1 && (char *)header + sizeof(block_header_t)+ header->size == (char *)header->next){
		block_header_t* next_block = header->next;	
		header->size += sizeof(block_header_t) + next_block->size;
		header->next = next_block->next;
		if (header->next != NULL) {			/* Edge Cases*/
			header->next->prev = header;
		}
		if (next_block == g_tail) {
			g_tail = header;
		}
	}
	/* merge with previous block */
	if( (header->prev) != NULL && (header->prev->is_free) == 1 && ((char *)header->prev + sizeof(block_header_t)+ header->prev->size == (char *)header)){
		block_header_t *prev_block = header->prev;
		prev_block->size += sizeof(block_header_t) + header->size;
		prev_block->next = header->next;
		if (prev_block->next != NULL) {
			prev_block->next->prev = prev_block;
		}
		if (header == g_tail) {
			g_tail = prev_block;
		}
	}
}