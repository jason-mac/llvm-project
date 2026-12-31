// RUN: %clang_cc1 -std=c++17 -fcxx-exceptions -fexceptions -triple x86_64-unknown-linux-gnu %s -fclangir -emit-cir -o %t.cir
// RUN: FileCheck --input-file=%t.cir -check-prefix=CIR %s
// RUN: %clang_cc1 -std=c++17 -fcxx-exceptions -fexceptions -triple x86_64-unknown-linux-gnu %s -fclangir -emit-llvm -o %t-cir.ll
// RUN: FileCheck --input-file=%t-cir.ll -check-prefixes=LLVM,EH %s
// RUN: %clang_cc1 -std=c++17 -fcxx-exceptions -fexceptions -triple x86_64-unknown-linux-gnu %s -emit-llvm -o %t.ll
// RUN: FileCheck --input-file=%t.ll -check-prefixes=OGCG,EH %s

typedef __typeof__(sizeof(0)) size_t;

// Declare the reserved placement operators.
void *operator new(size_t, void*) throw();

struct A { A(); ~A(); };

void test_reserved_placement_new(void *p) {
  new (p) A();
}

// CIR-LABEL:   cir.func {{.*}} @_Z27test_reserved_placement_newPv(
// CIR-SAME:                                   %[[ARG0:.*]]: !cir.ptr<!void>
// CIR:           %[[P:.*]] = cir.alloca "p" {{.*}} init : !cir.ptr<!cir.ptr<!void>>
// CIR:           cir.store %[[ARG0]], %[[P]] : !cir.ptr<!void>, !cir.ptr<!cir.ptr<!void>>
// CIR:           %[[PTR:.*]] = cir.load{{.*}} %[[P]] : !cir.ptr<!cir.ptr<!void>>, !cir.ptr<!void>
// CIR:           %[[PTR_A:.*]] = cir.cast bitcast %[[PTR]] : !cir.ptr<!void> -> !cir.ptr<!rec_A>
// CIR:           cir.call @_ZN1AC1Ev(%[[PTR_A]]) : (!cir.ptr<!rec_A>{{.*}}) -> ()

// LLVM-LABEL: define dso_local void @_Z27test_reserved_placement_newPv(
// LLVM-SAME:                                   ptr {{.*}} %[[ARG0:.*]]
// LLVM:         %[[P:.*]] = alloca ptr
// LLVM:         store ptr %[[ARG0:.*]], ptr %[[P]]
// LLVM:         %[[PTR:.*]] = load ptr, ptr %[[P]]
// LLVM:         call void @_ZN1AC1Ev(ptr {{.*}} %[[PTR]])

// OGCG-LABEL: define dso_local void @_Z27test_reserved_placement_newPv(
// OGCG-SAME:                                   ptr {{.*}} %[[ARG0:.*]]
// OGCG:         %[[P:.*]] = alloca ptr
// OGCG:         store ptr %[[ARG0:.*]], ptr %[[P]]
// OGCG:         %[[PTR:.*]] = load ptr, ptr %[[P]]
// OGCG:         call void @_ZN1AC1Ev(ptr {{.*}} %[[PTR]])

struct T {
  T();
  static void operator delete(void *, void *) noexcept;
};

void construct(void *buf) {
  new (buf) T;
}

// CIR-LABEL: @_Z9constructPv(
// CIR: %[[BUF:[0-9]+]] = cir.load
// CIR: cir.cleanup.scope {
// CIR: cir.call @_ZN1TC1Ev(
// CIR: } cleanup eh {
// CIR: cir.call @_ZN1TdlEPvS0_(%[[BUF]], %[[BUF]])

// EH-LABEL: define {{.*}} @_Z9constructPv(
// EH: %[[BUF:[a-zA-Z0-9._]+]] = load ptr,
// EH: invoke void @_ZN1TC1Ev(
// EH: landingpad
// EH: call void @_ZN1TdlEPvS0_(ptr {{.*}}%[[BUF]], ptr {{.*}}%[[BUF]])
// EH: resume

T *maybe_construct(bool c, void *buf) {
  return c ? new (buf) T : nullptr;
}

// CIR-LABEL: @_Z15maybe_constructbPv(
// CIR: %[[BUF_ADDR:[0-9]+]] = cir.alloca "buf"
// CIR: cir.ternary({{.*}}, true {
// CIR: %[[BUF:[0-9]+]] = cir.load{{.*}} %[[BUF_ADDR]] :
// CIR: cir.store{{.*}} %[[BUF]], %[[OBJECT_SLOT:[0-9]+]] :
// CIR: cir.store{{.*}} %[[BUF]], %[[PLACEMENT_SLOT:[0-9]+]] :
// CIR: cir.call @_ZN1TC1Ev(
// CIR: } cleanup eh {
// CIR: cir.if
// CIR: %[[OBJECT:[0-9]+]] = cir.load{{.*}} %[[OBJECT_SLOT]] :
// CIR: %[[PLACEMENT:[0-9]+]] = cir.load{{.*}} %[[PLACEMENT_SLOT]] :
// CIR: cir.call @_ZN1TdlEPvS0_(%[[OBJECT]], %[[PLACEMENT]])
// CIR: }, false {
// CIR-NEXT: %[[NULL:[0-9]+]] = cir.const #cir.ptr<null>
// CIR-NEXT: cir.yield %[[NULL]]

// EH-LABEL: define {{.*}} @_Z15maybe_constructbPv(
// EH: %[[BUF:[^ ]+]] = load ptr,
// EH: store ptr %[[BUF]], ptr %[[OBJECT_SLOT:[^,]+]],
// EH: store ptr %[[BUF]], ptr %[[PLACEMENT_SLOT:[^,]+]],
// EH: invoke void @_ZN1TC1Ev(
// EH: landingpad
// EH: br i1
// EH: %[[OBJECT:[^ ]+]] = load ptr, ptr %[[OBJECT_SLOT]],
// EH: %[[PLACEMENT:[^ ]+]] = load ptr, ptr %[[PLACEMENT_SLOT]],
// EH: call void @_ZN1TdlEPvS0_(ptr {{[^,]*}}%[[OBJECT]], ptr {{[^,]*}}%[[PLACEMENT]])
// EH: resume
