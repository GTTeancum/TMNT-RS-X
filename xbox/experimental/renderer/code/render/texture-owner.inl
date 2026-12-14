/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Requires the actual platform TD ownership registry from resident.inl. */
TmxTexBacking tmnxDescribeTexBacking(const void *data,unsigned logicalBytes){
    if(data){
      const unsigned b=td_bucket(data);
      for(const TdLive *m=td_index[b];m;m=m->next)if((const void *)m==data)
        return tmxTexPacked(m,sizeof(*m),m->file,m->fileBytes);
    }
    return tmxTexDense(data,logicalBytes);
}
