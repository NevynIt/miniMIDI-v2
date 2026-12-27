"""One serialized controller. Adapter methods are bounded by the supplied HAL."""
class Controller:
    def __init__(self, identity, nodes, record):
        if set(nodes) != {1,2,3} or not identity.commission():
            raise ValueError('commission')
        self.ids, self.nodes, self.record = identity, nodes, record
        self.state = {i:'cold' for i in nodes}
        self.gen = dict.fromkeys(nodes,0)
        self.next = dict.fromkeys(nodes,0)
        self.epoch = 0

    def change(self,i,phase,detail=''):
        self.state[i]=phase
        self.record(i,phase,detail)

    def invalidate(self,i,reason):
        old=self.gen[i]
        self.gen[i]=0
        if old and not self.ids.retire(i,old):
            raise RuntimeError('registry divergence')
        self.change(i,'invalid',reason)

    def prepare(self,i):
        n=self.nodes[i]
        self.invalidate(i,'withdraw')
        try:
            for stage in ('halt','reset','copy','zero','init'):
                getattr(n,stage)()
                self.change(i,stage)
            self.gen[i]=self.ids.enroll(i,n.uid)
            if not self.gen[i]:
                raise IOError('identity')
            self.change(i,'ready')
            return True
        except IOError as e:
            self.invalidate(i,str(e))
            return False

    def start(self,i,epoch,frame):
        if (self.state[i]!='ready' or frame<0 or frame%32 or frame>2**64-33
            or not 0<epoch<2**64 or epoch!=self.epoch):
            return False
        try:
            self.nodes[i].start(epoch,frame)
        except IOError as e:
            self.invalidate(i,str(e))
            return False
        self.next[i]=frame
        self.change(i,'live',f'epoch {epoch}, frame {frame}')
        return True

    def deploy(self,epoch):
        if not self.epoch<epoch<2**64:
            raise ValueError('epoch')
        for i in sorted(self.nodes):
            self.prepare(i)
        self.epoch=epoch
        return [i for i in sorted(self.nodes) if self.start(i,epoch,0)]

    def block(self,i,generation,epoch,frame,event):
        if (self.state[i]!='live' or epoch!=self.epoch or frame!=self.next[i]
            or frame>2**64-33 or generation!=self.gen[i] or not self.ids.current(i,generation)):
            return None
        try:
            samples=self.nodes[i].runtime(frame,event)
        except IOError as e:
            self.invalidate(i,str(e))
            return None
        self.next[i]+=32
        self.record(i,'block',f'frame {frame}, peak {max(map(abs,samples))}')
        return samples
