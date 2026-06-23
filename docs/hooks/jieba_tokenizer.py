import jieba

def jieba_tokenize(text):
    """Chinese tokenizer for lunr search via jieba."""
    return list(jieba.cut_for_search(text))