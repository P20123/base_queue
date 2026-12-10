#include <queue/queue.h>

#include <sys/uio.h>

#include <stdlib.h>
#include <string.h>
#include <setjmp.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdint.h>

#include <cmocka.h>

int init_one(void **state) {
    queue_t *queue = malloc(sizeof(queue_t));
    assert_non_null(queue);
    *state = queue;

    char *buf = malloc(5*sizeof(char));
    assert_non_null(buf);
    memset(buf, 0, 5);
    queue_init(queue, buf, 5);
    return 0;
}

int finish_one(void **state) {
    queue_t *queue = *state;
    free(queue->buffer);
    free(queue);
    return 0;
}

struct multi_queue_state {
    queue_t **queues;
    size_t num_queues;
};

int init_two(void **state) {
    struct multi_queue_state *st = malloc(sizeof(struct multi_queue_state));
    assert_non_null(st);
    st->num_queues = 2;
    st->queues = malloc(sizeof(queue_t *)*2);
    assert_non_null(st->queues);
    for(int i = 0; i < st->num_queues; i++) {
        queue_t *queue = malloc(sizeof(queue_t));
        assert_non_null(queue);
        char *buf = malloc(16);
        assert_non_null(buf);
        queue_init(queue, buf, 16);
        st->queues[i] = queue;
    }
    *state = st;
    return 0;
}

int finish_many(void **state) {
    struct multi_queue_state *st = *state;
    for(int i = 0; i < st->num_queues; i++) {
        free(st->queues[i]->buffer);
        free(st->queues[i]);
    }
    free(st->queues);
    free(st);
    return 0;
}

void test_queue_max(void **state) {
    queue_t *uut = (queue_t *)*state;
    queue_pop(uut);
    assert_false(uut->op_ok);
    uut->op_ok = true;
    queue_peek(uut);
    assert_false(uut->op_ok);
    queue_push(uut, 1);
    assert_int_equal(queue_pop(uut), 1);
    queue_push(uut, 2);
    queue_push(uut, 3);
    queue_push(uut, 4);
    queue_push(uut, 5);
    assert_int_equal(queue_pop(uut), 2);
    assert_int_equal(queue_pop(uut), 3);
    queue_push(uut, 6);
    assert_int_equal(queue_peek(uut), 4);
    assert_int_equal(queue_pop(uut), 4);
    assert_int_equal(queue_pop(uut), 5);
    queue_push(uut, 7);
    queue_push(uut, 8);
    queue_push(uut, 9);
    queue_push(uut, 10);
    queue_push(uut, 11);
    queue_push(uut, 12);
    assert_int_equal(uut->size, uut->cap);
    assert_int_equal(queue_pop(uut), 6);
}

void test_queue_roll(void **state) {
    queue_t *uut = (queue_t *)*state;
    queue_push(uut, 1);
    queue_push(uut, 2);
    assert_int_equal(queue_pop(uut), 1);
    queue_push(uut, 3);
    queue_push(uut, 4);
    queue_push(uut, 5);
    queue_push(uut, 6);
    assert_int_equal(uut->size, uut->cap);
}

void test_queue_empty_full_avail(void **state) {
    queue_t *uut = (queue_t *)*state;
    assert_true(QUEUE_EMPTY(uut));
    assert_false(QUEUE_FULL(uut));
    assert_int_equal(QUEUE_AVAIL(uut), 5);
    queue_push(uut, 7);
    assert_int_equal(QUEUE_AVAIL(uut), 4);
    queue_push(uut, 8);
    queue_push(uut, 9);
    queue_push(uut, 10);
    assert_int_equal(QUEUE_AVAIL(uut), 1);
    assert_false(QUEUE_EMPTY(uut));
    assert_false(QUEUE_FULL(uut));
    queue_push(uut, 11);
    assert_int_equal(QUEUE_AVAIL(uut), 0);
    assert_true(QUEUE_FULL(uut));
    queue_push(uut, 12);
    assert_true(QUEUE_FULL(uut));
    assert_int_equal(QUEUE_AVAIL(uut), 0);
}

void test_queue_iovs_single(void **state) {
    struct multi_queue_state *st = *state;
    struct iovec iovs[2];

    // empty queue behavior
    int count = queue_writeable_vecs(st->queues[0], iovs);
    assert_int_equal(count, 1);
    count = queue_readable_vecs(st->queues[0], iovs);
    assert_int_equal(count, 0);

    // full queue behavior
    queue_t *in = st->queues[0];
    int i = 0;
    while(!QUEUE_FULL(in)) queue_push(in, 'A' + (i++));
    count = queue_writeable_vecs(in, iovs);
    assert_int_equal(count, 0);
    count = queue_readable_vecs(in, iovs);
    assert_int_equal(count, 1);

    // write ptr lagging read ptr behavior where wr = buffer
    queue_pop(in);
    queue_pop(in);
    queue_pop(in);
    count = queue_readable_vecs(in, iovs);
    assert_int_equal(count, 1);
    assert_ptr_equal(iovs[0].iov_base, in->rd);
    assert_int_equal(iovs[0].iov_len, 13);

    count = queue_writeable_vecs(in, iovs);
    assert_int_equal(count, 1);
    assert_ptr_equal(iovs[0].iov_base, in->buffer);
    assert_int_equal(iovs[0].iov_len, 3);

    // write ptr lagging read ptr behavior where wr > buffer
    queue_push(in, 'Q');
    count = queue_readable_vecs(in, iovs);
    assert_int_equal(count, 2);
    assert_ptr_equal(iovs[0].iov_base, in->rd);
    assert_ptr_equal(iovs[0].iov_len, 13);
    assert_ptr_equal(iovs[1].iov_base, in->buffer);
    assert_ptr_equal(iovs[1].iov_len, 1);

    // rather than modify the rest of the test, we'll just manipulate the
    // structure back to what it was before 'Q' was pushed.
    in->wr = in->buffer;
    in->size--;

    // read ptr lagging write ptr behavior where rd = buffer
    i = 0;
    while(i < 13) { queue_pop(in); i++; }
    i = 0;
    while(i < 4) queue_push(in, 'Q' + (i++));
    count = queue_writeable_vecs(in, iovs);
    assert_int_equal(count, 1);
    assert_ptr_equal(iovs[0].iov_base, in->wr);
    assert_ptr_equal(iovs[0].iov_len, 12);
    count = queue_readable_vecs(in, iovs);
    assert_int_equal(count, 1);
    assert_ptr_equal(iovs[0].iov_base, in->buffer);
    assert_ptr_equal(iovs[0].iov_len, 4);

    // read ptr lagging write ptr behavior where rd > buffer
    queue_pop(in);
    count = queue_writeable_vecs(in, iovs);
    assert_int_equal(count, 2);
    assert_ptr_equal(iovs[0].iov_base, in->wr);
    assert_ptr_equal(iovs[0].iov_len, 12);
    assert_ptr_equal(iovs[1].iov_base, in->buffer);
    assert_ptr_equal(iovs[1].iov_len, 1);
    count = queue_readable_vecs(in, iovs);
    assert_int_equal(count, 1);
    assert_ptr_equal(iovs[0].iov_base, in->rd);
    assert_ptr_equal(iovs[0].iov_len, 3);
}

void test_queue_iovxfer_basic(void **state) {
    struct multi_queue_state *st = *state;
    struct iovec iovs_in[2];
    struct iovec iovs_out[2];
    int in_count, out_count;
    queue_t *in = st->queues[0];
    queue_t *out = st->queues[1];

    // no vecs
    int size = queue_pushv(out, iovs_in, 0);
    assert_int_equal(size, 0);
    size = queue_popv(in, iovs_out, 0);
    assert_int_equal(size, 0);

    // null vecs
    size = queue_pushv(out, NULL, 10);
    assert_int_equal(size, 0);
    size = queue_popv(in, NULL, 10);
    assert_int_equal(size, 0);

    // empty to empty
    in_count = queue_readable_vecs(in, iovs_in);
    out_count = queue_writeable_vecs(out, iovs_out);
    size = queue_pushv(out, iovs_in, in_count);
    assert_int_equal(size, 0);
    size = queue_popv(in, iovs_out, out_count);
    assert_int_equal(size, 0);

    // full to full
    int i = 0;
    while(!QUEUE_FULL(in)) queue_push(in, 'A' + (i++));
    i = 0;
    while(!QUEUE_FULL(out)) queue_push(out, 'A' + (i++));

    in_count = queue_readable_vecs(in, iovs_in);
    out_count = queue_writeable_vecs(out, iovs_out);
    size = queue_pushv(out, iovs_in, in_count);
    assert_int_equal(size, 0);
    size = queue_popv(in, iovs_out, out_count);
    assert_int_equal(size, 0);
}

void test_queue_iovxfer1(void **state) {
    struct multi_queue_state *st = *state;
    struct iovec iovs_in[2];
    struct iovec iovs_out[2];
    int in_count, out_count;
    queue_t *in = st->queues[0];
    queue_t *out = st->queues[1];

    int i = 0;
    while(!QUEUE_FULL(in)) queue_push(in, 'A' + (i++));

    // full to empty
    in_count = queue_readable_vecs(in, iovs_in);
    out_count = queue_writeable_vecs(out, iovs_out);

    int size = queue_pushv(out, iovs_in, in_count);
    assert_int_equal(size, QUEUE_SIZE(in));

    // partially full to empty, more invecs than outvecs
    queue_pop(in);
    queue_pop(in);
    queue_pop(in);
    queue_pop(in);
    queue_push(in, 'Q');
    queue_push(in, 'R');
    in_count = queue_readable_vecs(in, iovs_in);
    out_count = queue_writeable_vecs(out, iovs_out);
    assert_int_equal(in_count, 2);

}

void test_queue_iovxfer2(void **state) {
    struct multi_queue_state *st = *state;
    struct iovec iovs_in[2];
    struct iovec iovs_out[2];
    int in_count, out_count;
    queue_t *in = st->queues[0];
    queue_t *out = st->queues[1];

    int i = 0;
    while(!QUEUE_FULL(in)) queue_push(in, 'A' + (i++));

    in_count = queue_readable_vecs(in, iovs_in);
    size_t size = queue_pushv(out, iovs_in, in_count);
    assert_int_equal(size, QUEUE_SIZE(in));

    // partially full to empty, more outvecs than invecs
    out_count = queue_writeable_vecs(out, iovs_out);
    while(!QUEUE_EMPTY(in)) queue_pop(in);
    queue_push(in, 'A');
    queue_push(in, 'B');
    queue_pop(in);
    // swap
    queue_t *t = in;
    in = out;
    out = t;

    i = 0;
    while(!QUEUE_FULL(in)) queue_push(in, 'A' + (i++));
    in_count = queue_readable_vecs(in, iovs_in);
    out_count = queue_writeable_vecs(out, iovs_out);
    assert_int_equal(in_count, 1);
    assert_int_equal(out_count, 2);
    size = queue_pushv(out, iovs_in, in_count);
    assert_int_equal(size, 15);

}

void test_queue_drop(void **state) {
    struct multi_queue_state *st = *state;
    struct iovec iovs_in[2];
    struct iovec iovs_out[2];
    int in_count, out_count;
    queue_t *in = st->queues[0];
    queue_t *out = st->queues[1];

    // empty queue should not be drop-able
    assert_int_equal(queue_drop(in, 10), -1);

    int i = 0;
    while(!QUEUE_FULL(in)) queue_push(in, 'A' + (i++));

    queue_pop(in);
    queue_pop(in);
    queue_pop(in);
    queue_pop(in);
    queue_push(in, 'Q');
    queue_push(in, 'R');
    queue_push(in, 'S');
    queue_push(in, 'T');

    // full input, empty output (complete transfer, 1 outvec)
    in_count = queue_readable_vecs(in, iovs_in);
    out_count = queue_writeable_vecs(out, iovs_out);

    int size = queue_pushv(out, iovs_in, in_count);
    assert_int_equal(queue_drop(in, size), 0);
    assert_int_equal(QUEUE_SIZE(in), 0);
    assert_int_equal(QUEUE_SIZE(out), 16);
    assert_ptr_equal(in->wr, in->rd);
}

void test_queue_materialize(void **state) {
    // all cases in _phantom_update are covered by test_queue_drop, which makes
    // this test very straightforward
    struct multi_queue_state *st = *state;
    struct iovec iovs_in[2];
    struct iovec iovs_out[2];
    int in_count, out_count;
    queue_t *in = st->queues[0];
    queue_t *out = st->queues[1];

    // full queue should not be push-able
    int i = 0;
    while(!QUEUE_FULL(in)) queue_push(in, 'A' + (i++));
    assert_int_equal(queue_materialize(in, 10), -1);

    // test iov wrap-around
    for(int i = 0; i < 16; i++) {
        out->buffer[i] = 'A' + i;
    }
    assert_int_equal(queue_materialize(out, 10), 0);
    assert_ptr_equal(out->rd, out->wr-10);
    assert_int_equal(queue_materialize(out, 6), 0);
    assert_int_equal(queue_materialize(out, 1), -1);
    queue_pop(out);
    queue_pop(out);
    queue_push(out, 'L');
    queue_push(out, 'M');
    assert_ptr_equal(out->wr, out->rd);
}

int main(int argc, char **argv) {
    const struct CMUnitTest tests[] = {
        cmocka_unit_test_setup_teardown(test_queue_max, init_one, finish_one),
        cmocka_unit_test_setup_teardown(test_queue_roll, init_one, finish_one),
        cmocka_unit_test_setup_teardown(test_queue_empty_full_avail, init_one, finish_one),
        cmocka_unit_test_setup_teardown(test_queue_iovs_single, init_two, finish_many),
        cmocka_unit_test_setup_teardown(test_queue_iovxfer_basic, init_two, finish_many),
        cmocka_unit_test_setup_teardown(test_queue_iovxfer1, init_two, finish_many),
        cmocka_unit_test_setup_teardown(test_queue_iovxfer2, init_two, finish_many),
        cmocka_unit_test_setup_teardown(test_queue_drop, init_two, finish_many),
        cmocka_unit_test_setup_teardown(test_queue_materialize, init_two, finish_many)
    };
    return cmocka_run_group_tests(tests, NULL, NULL);
}
