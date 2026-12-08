def resolved(resolve, reject):
    resolve(5)


def doubled(value):
    return value * 2


def show(value):
    print('value:', value)
    return value


def failed(resolve, reject):
    reject('boom')


def on_error(reason):
    print('error')
    return reason


def raise_type_error(value):
    return value + 'a'


# 1. then 链：回调经由事件循环异步按序执行
Promise(resolved).then(doubled).then(show)

# 2. catch 捕获 rejection
Promise(failed).catch(on_error)

# 3. catch 挂在 fulfilled 的 promise 上必须透传：
#    不执行 on_error，也不让下游 promise 卡在 PENDING
Promise(resolved).catch(on_error)

# 4. then 里抛出的异常要能落到后面的 catch
Promise(resolved).then(raise_type_error).catch(on_error)
