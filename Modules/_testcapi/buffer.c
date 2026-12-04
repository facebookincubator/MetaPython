/* Test PEP 688 - Buffers */

#include "parts.h"

#include <string.h>


#include <stddef.h>                 // offsetof

typedef struct {
    PyObject_HEAD
    PyObject *obj;
    Py_ssize_t references;
} testBufObject;

#define testBufObject_CAST(op)  ((testBufObject *)(op))

static PyObject *
testbuf_new(PyTypeObject *type, PyObject *args, PyObject *kwds)
{
    PyObject *obj = PyBytes_FromString("test");
    if (obj == NULL) {
        return NULL;
    }
    testBufObject *self = (testBufObject *)type->tp_alloc(type, 0);
    if (self == NULL) {
        Py_DECREF(obj);
        return NULL;
    }
    self->obj = obj;
    self->references = 0;
    return (PyObject *)self;
}

static int
testbuf_traverse(PyObject *op, visitproc visit, void *arg)
{
    testBufObject *self = testBufObject_CAST(op);
    Py_VISIT(self->obj);
    return 0;
}

static int
testbuf_clear(PyObject *op)
{
    testBufObject *self = testBufObject_CAST(op);
    Py_CLEAR(self->obj);
    return 0;
}

static void
testbuf_dealloc(PyObject *op)
{
    testBufObject *self = testBufObject_CAST(op);
    PyObject_GC_UnTrack(self);
    Py_XDECREF(self->obj);
    Py_TYPE(self)->tp_free(self);
}

static int
testbuf_getbuf(PyObject *op, Py_buffer *view, int flags)
{
    testBufObject *self = testBufObject_CAST(op);
    int buf = PyObject_GetBuffer(self->obj, view, flags);
    if (buf == 0) {
        Py_SETREF(view->obj, Py_NewRef(self));
        self->references++;
    }
    return buf;
}

static void
testbuf_releasebuf(PyObject *op, Py_buffer *Py_UNUSED(view))
{
    testBufObject *self = testBufObject_CAST(op);
    self->references--;
    assert(self->references >= 0);
}

static PyBufferProcs testbuf_as_buffer = {
    .bf_getbuffer = testbuf_getbuf,
    .bf_releasebuffer = testbuf_releasebuf,
};

static struct PyMemberDef testbuf_members[] = {
    {"references", Py_T_PYSSIZET, offsetof(testBufObject, references), Py_READONLY},
    {NULL},
};

static PyTypeObject testBufType = {
    PyVarObject_HEAD_INIT(NULL, 0)
    .tp_name = "testBufType",
    .tp_basicsize = sizeof(testBufObject),
    .tp_flags = Py_TPFLAGS_DEFAULT | Py_TPFLAGS_HAVE_GC,
    .tp_new = testbuf_new,
    .tp_dealloc = testbuf_dealloc,
    .tp_traverse = testbuf_traverse,
    .tp_clear = testbuf_clear,
    .tp_as_buffer = &testbuf_as_buffer,
    .tp_members = testbuf_members
};

/* Get the pointer from a buffer-supporting object as a PyLong.
 *
 * Used to test alignment properties. */
static PyObject *
buffer_pointer_as_int(PyObject *Py_UNUSED(module), PyObject *obj)
{
    PyObject *out;
    Py_buffer view;
    if (PyObject_GetBuffer(obj, &view, PyBUF_SIMPLE) != 0) {
        return NULL;
    }
    out = PyLong_FromVoidPtr(view.buf);
    PyBuffer_Release(&view);
    return out;
}

static PyObject *
clear_memoryview(PyObject *Py_UNUSED(module), PyObject *obj)
{
    if (!PyMemoryView_Check(obj)) {
        PyErr_SetString(PyExc_TypeError, "memoryview expected");
        return NULL;
    }
    if (Py_TYPE(obj)->tp_clear(obj) < 0) {
        return NULL;
    }
    Py_RETURN_NONE;
}

static PyMethodDef test_methods[] = {
    {"buffer_pointer_as_int", buffer_pointer_as_int, METH_O},
    {"clear_memoryview", clear_memoryview, METH_O},
    {NULL},
};


/* An exporter whose view belongs to a new object it does not keep a reference
   to: releasing the view frees the memory.  Formats that borrow a pointer out
   of a released view must reject it. */
static int
freshowner_getbuf(PyObject *self, Py_buffer *view, int flags)
{
    PyObject *owner = PyBytes_FromStringAndSize(NULL, 4096);
    if (owner == NULL) {
        return -1;
    }
    memset(PyBytes_AS_STRING(owner), 'F', 4096);
    int res = PyBuffer_FillInfo(view, owner, PyBytes_AS_STRING(owner),
                                PyBytes_GET_SIZE(owner), 1, flags);
    Py_DECREF(owner);
    return res;
}

static PyBufferProcs freshowner_as_buffer = {
    .bf_getbuffer = freshowner_getbuf,
};


/* The same, but writable: the view is taken from a fresh bytearray this type
   does not keep, so releasing the view frees it. */
static int
freshownerw_getbuf(PyObject *self, Py_buffer *view, int flags)
{
    PyObject *owner = PyByteArray_FromStringAndSize(NULL, 4096);
    if (owner == NULL) {
        return -1;
    }
    memset(PyByteArray_AS_STRING(owner), 'W', 4096);
    int res = PyObject_GetBuffer(owner, view, flags);
    Py_DECREF(owner);
    return res;
}

static PyBufferProcs freshownerw_as_buffer = {
    .bf_getbuffer = freshownerw_getbuf,
};

static PyTypeObject testFreshOwnerWType = {
    PyVarObject_HEAD_INIT(NULL, 0)
    .tp_name = "testFreshOwnerWBuf",
    .tp_basicsize = sizeof(PyObject),
    .tp_flags = Py_TPFLAGS_DEFAULT,
    .tp_new = PyType_GenericNew,
    .tp_as_buffer = &freshownerw_as_buffer,
};

static PyTypeObject testFreshOwnerType = {
    PyVarObject_HEAD_INIT(NULL, 0)
    .tp_name = "testFreshOwnerBuf",
    .tp_basicsize = sizeof(PyObject),
    .tp_flags = Py_TPFLAGS_DEFAULT,
    .tp_new = PyType_GenericNew,
    .tp_as_buffer = &freshowner_as_buffer,
};


int
_PyTestCapi_Init_Buffer(PyObject *m) {
    if (PyType_Ready(&testFreshOwnerType) < 0) {
        return -1;
    }
    if (PyModule_AddObjectRef(m, "testFreshOwnerBuf",
                              (PyObject *)&testFreshOwnerType)) {
        return -1;
    }
    if (PyType_Ready(&testFreshOwnerWType) < 0) {
        return -1;
    }
    if (PyModule_AddObjectRef(m, "testFreshOwnerWBuf",
                              (PyObject *)&testFreshOwnerWType)) {
        return -1;
    }
    if (PyType_Ready(&testBufType) < 0) {
        return -1;
    }
    if (PyModule_AddObjectRef(m, "testBuf", (PyObject *)&testBufType)) {
        return -1;
    }
    if (PyModule_AddFunctions(m, test_methods) < 0) {
        return -1;
    }

    return 0;
}
