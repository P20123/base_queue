#include <queue/queue.h>

#include <string.h>

#define _MIN(x, y) ((x) < (y) ? (x):(y))

static size_t _iov_xfer(const struct iovec *inputs, int inlen,
        const struct iovec *outputs, int outlen);

queue_t *queue_init(queue_t *self, char *buf, size_t size) {
    self->buffer = buf;
    self->cap = size;
    self->size = 0;
    self->rd = self->buffer;
    self->wr = self->buffer;
    self->op_ok = true;
    return self;
}


char queue_pop(queue_t *self) {
    char val = 0;
    if(self->size > 0){
        self->op_ok = true;
        self->size--;
        val = *self->rd;
        if(self->rd - self->buffer == self->cap - 1) {
            self->rd = self->buffer;
        }
        else {
            self->rd++;
        }
    }
    else {
        self->op_ok = false;
    }
    return val;
}


void queue_push(queue_t *self, char val) {
    if(self->size < self->cap) {
        *self->wr = val;
        self->size++;
        if(self->wr == self->buffer + self->cap - 1) {
            self->wr = self->buffer;
        }
        else {
            self->wr++;
        }
        self->op_ok = true;
    }
    else {
        self->op_ok = false;
    }
}

char queue_peek(queue_t *self) {
    char val = 0;
    if(self->size > 0) {
        self->op_ok = true;
        val = *self->rd;
    }
    else {
        self->op_ok = false;
    }
    return val;
}

int queue_writeable_vecs(const queue_t *self, struct iovec vec[2]) {
    if(QUEUE_EMPTY(self)) {
        vec[0].iov_base = self->buffer;
        vec[0].iov_len = self->cap;
        return 1;
    }
    if(QUEUE_FULL(self)) {
        return 0;
    }
    if(self->wr < self->rd) {
        // only have space b/t wr and rd pointers
        vec[0].iov_base = self->wr;
        vec[0].iov_len = QUEUE_AVAIL(self);
        return 1;
    }

    // have space b/t wr and end, also start and rd
    unsigned avail = 0;
    vec[0].iov_base = self->wr;
    vec[0].iov_len = (self->buffer + self->cap) - self->wr;
    if((avail = self->rd - self->buffer) > 0) {
        vec[1].iov_base = self->buffer;
        vec[1].iov_len = avail;
        return 2;
    }
    return 1;
}

int queue_readable_vecs(const queue_t *self, struct iovec vec[2]) {
    if(QUEUE_EMPTY(self)) {
        return 0;
    }
    if(self->rd < self->wr) {
        vec[0].iov_base = self->rd;
        vec[0].iov_len = self->wr - self->rd;
        return 1;
    }
    // data is ready between rd and end, also start and wr
    unsigned avail = 0;
    vec[0].iov_base = self->rd;
    vec[0].iov_len = (self->buffer + self->cap) - self->rd;
    if((avail = self->wr - self->buffer) > 0) {
        vec[1].iov_base = self->buffer;
        vec[1].iov_len = avail;
        return 2;
    }
    return 1;
}

size_t queue_pushv(queue_t *self, const struct iovec *vec, int iovcnt) {
    struct iovec outputs[2];
    int outlen = queue_writeable_vecs(self, outputs);
    return _iov_xfer(vec, iovcnt, outputs, outlen);
}

size_t queue_popv(queue_t *self, const struct iovec *vec, int iovcnt) {
    struct iovec inputs[2];
    int inlen = queue_readable_vecs(self, inputs);
    return _iov_xfer(inputs, inlen, vec, iovcnt);
}

static size_t _iov_xfer(const struct iovec *inputs, int inlen,
        const struct iovec *outputs, int outlen) {
    size_t total = 0;
    const struct iovec *invec = &inputs[0];
    const struct iovec *outvec = &outputs[0];
    int which_in = 0;
    int which_out = 0;
    size_t invec_read = 0;
    size_t outvec_written = 0;
    if(inlen == 0 || outlen == 0 || inputs == NULL || outputs == NULL) return 0;

    for(;;) {
        if(invec_read >= invec->iov_len) {
            // exit if there are no more input regions
            if(++which_in == inlen) break;
            invec = &inputs[which_in];
            invec_read = 0;
        }
        if(outvec_written >= outvec->iov_len) {
            // exit if there are no more output regions
            if(++which_out == outlen) break;
            outvec = &outputs[which_out];
            outvec_written = 0;
        }
        size_t sz = _MIN(outvec->iov_len, invec->iov_len);
        memcpy(outvec->iov_base + outvec_written, invec->iov_base + invec_read,
            sz);
        outvec_written += sz;
        invec_read += sz;
        total += sz;
    }
    return total;
}
