import math

def opt_comparisons(rev_size, batch_size):
    total = 0
    lo = 0
    for i in range(batch_size):
        new_add = math.ceil(math.log(rev_size - lo, 2)) 
        #print("%d %d %d" % (lo, rev_size, new_add))
        total += new_add
        lo += rev_size / batch_size
    return total

def opt_comparisons2(rev_size, batch_size):
    total = 0
    lo = 0
    hi = rev_size
    for i in range(batch_size):
        new_add = math.ceil(math.log(hi - lo, 2))
        total += new_add
        if i % 2 == 0:
            lo += rev_size / batch_size
        else:
            hi -= rev_size / batch_size
    return total

def opt_comparisons3(rev_size, batch_size):
    total = 0
    array = [x for x in range(batch_size)]
    
    def helper(lo, hi, array):
        length = len(array)
        if length <= 1 or lo >= hi:
            return 0
        total = math.ceil(math.log(hi - lo, 2))
        mid = (int)(length / 2)
        total += helper(lo, (hi + lo) / 2 - 1, array[0 : mid - 1])
        total += helper((hi + lo) / 2 + 1, hi, array[mid + 1 : length])
        return total
    
    return helper(0, rev_size, array)

rev_size = 10000
batch_size = 1000

t1 = batch_size * math.ceil(math.log(rev_size, 2))
t2 = opt_comparisons(rev_size, batch_size)
t3 = opt_comparisons2(rev_size, batch_size)
t4 = opt_comparisons3(rev_size, batch_size)
print("total: %d %d %d %d\n" % (t1, t2, t3, t4))
