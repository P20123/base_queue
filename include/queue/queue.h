#pragma once
#include <stddef.h>
#include <stdbool.h>

#include <sys/uio.h>

typedef struct {
    char *buffer;
    size_t cap;
    size_t size;
    char *rd, *wr;
    bool op_ok;
} queue_t;

#define QUEUE_EMPTY(q) ((q)->size == 0)
#define QUEUE_FULL(q) ((q)->size == (q)->cap)
#define QUEUE_RESET(q) ((q)->size = 0, (q)->rd = (q)->buffer, (q)->wr = (q)->buffer, (q)->op_ok = true)
#define QUEUE_AVAIL(q) ((q)->cap - (q)->size)
#define QUEUE_OK(q) ((q)->op_ok)
#define QUEUE_SIZE(q) ((q)->size)

/**
 * Initialize a queue.
 * @param self the queue
 * @param buffer the location of the underlying buffer
 * @param size the size of the underlying buffer, in bytes
 * @return pointer to the initialized queue.
 */
queue_t *queue_init(queue_t *self, char *buf, size_t size);


/**
 * Get the first element of the queue
 * @param self the queue
 * @return first element in the queue
 */
char queue_pop(queue_t *self);

/**
 * Add a new element of a given size to the queue.
 * @param self the queue
 * @param val pointer to the value to push
 */
void queue_push(queue_t *self, char val);

/**
 * View the last element without removal. Sets op_ok
 * @param self the queue
 * @return value on top of queue.
 */
char queue_peek(queue_t *self);

/**
 * Drop count bytes from the queue, as if queue_pop had been called count times
 * (but without actually doing that). Intended for use with queue_readable_vecs.
 * After using the returned vectors with writev/queue_popv/etc., call this
 * function with the number of bytes written by those calls to update the queue
 * with the number of bytes it should consider to have been read.
 * @param self the queue
 * @param count number of bytes to drop
 * @return 0 if successful, -1 if the number of requested bytes was not present.
 */
int queue_drop(queue_t *self, size_t count);

/**
 * Insert count bytes into the queue, as if queue_push had been called count
 * times (but without actually doing that). Intended for use with
 * queue_writeable_vecs. After using the returned vectors with
 * readv/queue_popv/etc., call this function with the number of bytes written
 * by those calls to update the queue with the number of bytes it should
 * consider to have been written.
 * @param self the queue
 * @param count number of bytes to mark as added
 * @return 0 if successful, -1 if the number of requested bytes was not present.
 */
int queue_materialize(queue_t *self, size_t count);

/**
 * Fill in *vec with entries which will fill the queue if written.
 * @param self the queue
 * @param vec [out] vectors which will contain the queue's writable range(s)
 * @return  number of vectors filled in within vec, maximum two. Zero if the
 * queue was not valid or there were no free bytes in the queue.
 */
int queue_writeable_vecs(const queue_t *self, struct iovec vec[2]);

/**
 * Fill in *vec with entries which will empty the queue if read.
 * @param self the queue
 * @param vec [out] vectors which will contain the queue's readable range(s)
 * @return  number of vectors filled in within vec, maximum two. Zero if the
 * queue was not valid or there were no available bytes.
 */
int queue_readable_vecs(const queue_t *self, struct iovec vec[2]);

/**
 * Write into the queue from the provided vectors, updating the queue's state.
 * Similar to POSIX writev(), replacing the file with a queue.
 * @param self the queue
 * @param vec the vectors describing regions to load into the queue.
 * @param iovcnt the number of vectors in vec
 * @return number of bytes written
 */
size_t queue_pushv(queue_t *self, const struct iovec *vec, int iovcnt);

/**
 * Read out of the queue into the provided vectors, updating the queue's state.
 * Similar to POSIX readv(), replacing the file with a queue.
 * @param self the queue
 * @param vec the vectors describing regions to read out of the queue
 * @param iovcnt the number of vectors in vec
 * @return number of bytes written
 */
size_t queue_popv(queue_t *self, const struct iovec *vec, int iovcnt);
